#!/usr/bin/env python3
"""Erzeugt das CPU-Testprogramm: PowerPC-Einzelbefehle und zufaellige Befehlsfolgen samt Eingaben.

Derselbe Maschinencode laeuft in Dolphin (test.dol), in qemu (test.elf, ohne Paired Singles) und durch
den Uebersetzer (recomp.yml + MAP.txt). Alles ist hier selbst erzeugt; Spieldaten kommen nicht vor.
"""
import json
import random
import struct
import subprocess
import sys
from pathlib import Path

CODE, DATA, DRIVER, OUT = 0x80004000, 0x80200000, 0x80600000, 0x80800000
RECORD = 64
HERE = Path(__file__).resolve().parent


# --- Befehlskodierung ---------------------------------------------------------------------------
def d_form(op, d, a, imm): return op << 26 | d << 21 | a << 16 | imm & 0xFFFF
def x_form(op, d, a, b, xo, rc=0): return op << 26 | d << 21 | a << 16 | b << 11 | xo << 1 | rc
def a_form(op, d, a, b, c, xo, rc=0): return op << 26 | d << 21 | a << 16 | b << 11 | c << 6 | xo << 1 | rc
def m_form(op, s, a, sh, mb, me, rc=0): return op << 26 | s << 21 | a << 16 | sh << 11 | mb << 6 | me << 1 | rc
def psq(op, d, a, w, i, imm): return op << 26 | d << 21 | a << 16 | w << 15 | i << 12 | imm & 0xFFF
def spr(xo, r, n): return 31 << 26 | r << 21 | (n & 31) << 16 | (n >> 5) << 11 | xo << 1
def mtspr(n, r): return spr(467, r, n)
def mfspr(r, n): return spr(339, r, n)
def mfcr(r): return x_form(31, r, 0, 0, 19)
def mtcr(r): return 31 << 26 | r << 21 | 0xFF << 12 | 144 << 1
def li(r, v): return d_form(14, r, 0, v)
def lis(r, v): return d_form(15, r, 0, v)
def ori(r, v): return d_form(24, r, r, v)
def lwz(r, o, a): return d_form(32, r, a, o)
def stw(r, o, a): return d_form(36, r, a, o)
def lfd(f, o, a): return d_form(50, f, a, o)
def stfd(f, o, a): return d_form(54, f, a, o)


BLR = 0x4E800020
XER = 1

ARITH = {"add": 266, "addc": 10, "adde": 138, "subf": 40, "subfc": 8, "subfe": 136,
         "mullw": 235, "mulhw": 75, "mulhwu": 11, "divw": 491, "divwu": 459}
UNARY = {"neg": 104, "addme": 234, "addze": 202, "subfme": 232, "subfze": 200}
LOGIC = {"and": 28, "andc": 60, "or": 444, "nor": 124, "xor": 316, "eqv": 284, "nand": 476, "orc": 412,
         "slw": 24, "srw": 536, "sraw": 792}
EXTEND = {"cntlzw": 26, "extsb": 954, "extsh": 922}
CR_OPS = {"crand": 257, "crandc": 129, "creqv": 289, "crnand": 225, "crnor": 33, "cror": 449, "crorc": 417, "crxor": 193}
FP3 = {"madd": 29, "msub": 28, "nmadd": 31, "nmsub": 30}
FP2 = {"add": 21, "sub": 20, "div": 18}
FP1 = {"frsp": 12, "fctiw": 14, "fctiwz": 15, "fneg": 40, "fabs": 264, "fnabs": 136, "fmr": 72}


def integer_ops():
    for rc in (0, 1):
        dot = "." * rc
        for name, xo in ARITH.items(): yield name + dot, [x_form(31, 8, 5, 6, xo, rc)]
        for name, xo in UNARY.items(): yield name + dot, [x_form(31, 8, 5, 0, xo, rc)]
        for name, xo in LOGIC.items(): yield name + dot, [x_form(31, 5, 8, 6, xo, rc)]
        for name, xo in EXTEND.items(): yield name + dot, [x_form(31, 5, 8, 0, xo, rc)]
        for sh in (0, 1, 15, 31): yield f"srawi{dot}_{sh}", [x_form(31, 5, 8, sh, 824, rc)]
        for sh, mb, me in ((0, 0, 31), (5, 3, 20), (31, 31, 0), (17, 28, 4), (2, 0, 29)):
            yield f"rlwinm{dot}_{sh}_{mb}_{me}", [m_form(21, 5, 8, sh, mb, me, rc)]
            yield f"rlwimi{dot}_{sh}_{mb}_{me}", [m_form(20, 5, 8, sh, mb, me, rc)]
            yield f"rlwnm{dot}_{mb}_{me}_{sh}", [m_form(23, 5, 8, 6, mb, me, rc)]
    for imm in (0, 1, 0x7FFF, 0x8000, 0xFFFF):
        for name, op in (("addi", 14), ("addic", 12), ("addic.", 13), ("addis", 15), ("mulli", 7), ("subfic", 8)):
            yield f"{name}_{imm:x}", [d_form(op, 8, 5, imm)]
        for name, op in (("ori", 24), ("oris", 25), ("xori", 26), ("xoris", 27), ("andi.", 28), ("andis.", 29)):
            yield f"{name}_{imm:x}", [d_form(op, 5, 8, imm)]
        for crf in (0, 5):
            yield f"cmpwi_{crf}_{imm:x}", [d_form(11, crf << 2, 5, imm)]
            yield f"cmplwi_{crf}_{imm:x}", [d_form(10, crf << 2, 5, imm)]
    for crf in (0, 5):
        yield f"cmpw_{crf}", [x_form(31, crf << 2, 5, 6, 0)]
        yield f"cmplw_{crf}", [x_form(31, crf << 2, 5, 6, 32)]
    for name, xo in CR_OPS.items():
        yield name, [mtcr(5), x_form(19, 6, 1, 29, xo)]
    yield "mcrf", [mtcr(5), x_form(19, 2 << 2, 7 << 2, 0, 0)]
    yield "mcrxr", [x_form(31, 3 << 2, 0, 0, 512)]
    yield "mtcrf", [31 << 26 | 5 << 21 | 0x5A << 12 | 144 << 1]
    # 64-Bit-Ketten: Uebertrag zwischen zwei Befehlen
    yield "add64", [x_form(31, 8, 5, 6, 10), x_form(31, 9, 6, 7, 138)]
    yield "sub64", [x_form(31, 8, 5, 6, 8), x_form(31, 9, 6, 7, 136)]
    # Speicher mit vertauschten Bytes und Teilworten
    for name, load, store in (("lbz", 34, 38), ("lhz", 40, 44), ("lha", 42, 44)):
        yield name, [d_form(store, 5, 4, 48), d_form(load, 8, 4, 48)]
    for name, load, store in (("lwbrx", 534, 662), ("lhbrx", 790, 918)):
        yield name, [li(10, 48), x_form(31, 5, 4, 10, store), lwz(8, 48, 4), x_form(31, 9, 4, 10, load)]


def scalar_ops():
    for suffix, op in (("", 63), ("s", 59)):
        for name, xo in FP2.items(): yield f"f{name}{suffix}", [a_form(op, 4, 1, 2, 0, xo)]
        yield f"fmul{suffix}", [a_form(op, 4, 1, 0, 3, 25)]
        for name, xo in FP3.items(): yield f"f{name}{suffix}", [a_form(op, 4, 1, 2, 3, xo)]
    yield "fsel", [a_form(63, 4, 1, 2, 3, 23)]
    yield "fres", [a_form(59, 4, 0, 1, 0, 24)]
    yield "frsqrte", [a_form(63, 4, 0, 1, 0, 26)]
    for name, xo in FP1.items(): yield name, [x_form(63, 4, 0, 1, xo)]
    for crf in (0, 5):
        yield f"fcmpu_{crf}", [x_form(63, crf << 2, 1, 2, 0)]
        yield f"fcmpo_{crf}", [x_form(63, crf << 2, 1, 2, 32)]
    yield "stfs_lfs", [d_form(52, 1, 4, 48), d_form(48, 4, 4, 48)]
    yield "stfiwx", [li(10, 48), x_form(31, 1, 4, 10, 983), d_form(48, 4, 4, 48)]


def paired_ops():
    for name, xo in FP2.items(): yield f"ps_{name}", [a_form(4, 4, 1, 2, 0, xo)]
    for name, xo in (("mul", 25), ("muls0", 12), ("muls1", 13)): yield f"ps_{name}", [a_form(4, 4, 1, 0, 3, xo)]
    for name, xo in (*FP3.items(), ("sel", 23), ("sum0", 10), ("sum1", 11), ("madds0", 14), ("madds1", 15)):
        yield f"ps_{name}", [a_form(4, 4, 1, 2, 3, xo)]
    yield "ps_res", [a_form(4, 4, 0, 1, 0, 24)]
    yield "ps_rsqrte", [a_form(4, 4, 0, 1, 0, 26)]
    for name, xo in (("neg", 40), ("mr", 72), ("nabs", 136), ("abs", 264)):
        yield f"ps_{name}", [x_form(4, 4, 0, 1, xo)]
    for name, xo in (("merge00", 528), ("merge01", 560), ("merge10", 592), ("merge11", 624)):
        yield f"ps_{name}", [x_form(4, 4, 1, 2, xo)]
    for name, xo in (("cmpu0", 0), ("cmpo0", 32), ("cmpu1", 64), ("cmpo1", 96)):
        yield f"ps_{name}", [x_form(4, 5 << 2, 1, 2, xo)]


def quantized_ops():
    """Laden: Rohbytes aus der Eingabe. Speichern: Gleitkommapaar aus der Eingabe."""
    for kind, tag in ((0, "f32"), (4, "u8"), (5, "u16"), (6, "s8"), (7, "s16")):
        for scale in ((0,) if kind == 0 else (0, 1, 8, 31, 32, 63)):
            gqr = (scale << 8 | kind) * 0x10001
            setup = [lis(10, gqr >> 16), ori(10, gqr & 0xFFFF), mtspr(912 + 3, 10)]
            for w in (0, 1):
                yield f"psq_l_{tag}_{scale}_{w}", "load", setup + [psq(56, 4, 3, w, 3, 0)]
                yield f"psq_st_{tag}_{scale}_{w}", "store", setup + [psq(60, 1, 4, w, 3, 0)]


# --- Zufaellige Folgen ---------------------------------------------------------------------------
def integer_sequence(rng):
    def reg(): return rng.randrange(5, 13)
    # divw/divwu fehlen: Division durch 0 ist nicht festgelegt und wuerde sich fortpflanzen.
    arith = [xo for name, xo in ARITH.items() if not name.startswith("div")]
    code, skip = [], 0
    for _ in range(14):
        rc = rng.random() < 0.3
        kind = rng.randrange(9)
        if kind == 0: word = x_form(31, reg(), reg(), reg(), rng.choice(arith), rc)
        elif kind == 1: word = x_form(31, reg(), reg(), 0, rng.choice(list(UNARY.values())), rc)
        elif kind == 2: word = x_form(31, reg(), reg(), reg(), rng.choice(list(LOGIC.values())), rc)
        elif kind == 3: word = m_form(rng.choice((20, 21)), reg(), reg(), rng.randrange(32), rng.randrange(32), rng.randrange(32), rc)
        elif kind == 4: word = d_form(rng.choice((7, 8, 12, 13, 14, 15, 24, 26, 28)), reg(), reg(), rng.randrange(65536))
        elif kind == 5: word = x_form(31, rng.randrange(8) << 2, reg(), reg(), rng.choice((0, 32)))
        elif kind == 6: word = x_form(19, rng.randrange(32), rng.randrange(32), rng.randrange(32), rng.choice(list(CR_OPS.values())))
        elif kind == 7: word = x_form(31, reg(), reg(), rng.randrange(32), 824, rc)
        elif skip == 0:
            # bc ueber zwei Befehle. Bit 3 (bso/bns) fehlt: der Uebersetzer lehnt es ab, das Spiel nutzt es nicht.
            word = 16 << 26 | rng.choice((4, 12)) << 21 | (rng.randrange(8) << 2 | rng.randrange(3)) << 16 | 12
            skip = 3
        else: word = mfcr(reg())
        skip = max(0, skip - 1)
        code.append(word)
    return code + [0x60000000, 0x60000000]


def paired_sequence(rng):
    def reg(): return rng.randrange(1, 7)
    code = []
    for _ in range(12):
        kind = rng.randrange(6)
        if kind == 0: word = a_form(4, reg(), reg(), reg(), 0, rng.choice((20, 21)))
        elif kind == 1: word = a_form(4, reg(), reg(), 0, reg(), rng.choice((25, 12, 13)))
        elif kind == 2: word = a_form(4, reg(), reg(), reg(), reg(), rng.choice((28, 29, 30, 31, 10, 11, 14, 15, 23)))
        elif kind == 3: word = x_form(4, reg(), reg(), reg(), rng.choice((528, 560, 592, 624)))
        elif kind == 4: word = x_form(4, reg(), 0, reg(), rng.choice((40, 72, 136, 264)))
        else: word = a_form(59, reg(), reg(), reg(), reg(), rng.choice((29, 28, 30, 31)))  # einfach, setzt beide Haelften
        code.append(word)
    return code


def scalar_sequence(rng):
    def reg(): return rng.randrange(1, 7)
    code = []
    for _ in range(12):
        op, kind = rng.choice((59, 63)), rng.randrange(4)
        if kind == 0: word = a_form(op, reg(), reg(), reg(), 0, rng.choice((20, 21, 18)))
        elif kind == 1: word = a_form(op, reg(), reg(), 0, reg(), 25)
        elif kind == 2: word = a_form(op, reg(), reg(), reg(), reg(), rng.choice((28, 29, 30, 31)))
        else: word = x_form(63, reg(), 0, reg(), rng.choice((12, 40, 72, 264)))
        code.append(word)
    return code


# --- Eingaben -------------------------------------------------------------------------------------
INTS = [0, 1, 2, 0x1F, 0x20, 0x3F, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x12345678, 0x7FFFFFFF,
        0x80000000, 0x80000001, 0xDEADBEEF, 0xFFFF8000, 0xFFFFFFFE, 0xFFFFFFFF]
F32 = [0x00000000, 0x80000000, 0x00000001, 0x807FFFFF, 0x00800000, 0x80800001, 0x3F800000, 0xBF800000, 0x3F800001,
       0x3FFFFFFF, 0x40490FDB, 0x7F7FFFFF, 0xFF7FFFFF, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC12345, 0x7F812345,
       0x33800000, 0x4B7FFFFF, 0x43000000, 0x46FFFE00, 0xC7000000]
F64 = [0x0000000000000000, 0x8000000000000000, 0x0000000000000001, 0x800FFFFFFFFFFFFF, 0x0010000000000000,
       0x3FF0000000000000, 0xBFF0000000000000, 0x3FF0000000000001, 0x3FF0000010000000, 0x3FF0000008000000,
       0x3FF0000018000000, 0x3FFFFFFFFFFFFFFF, 0x7FEFFFFFFFFFFFFF, 0x7FF0000000000000, 0xFFF0000000000000,
       0x7FF8000000000000, 0xFFF8000012345678, 0x7FF0000012345678, 0x3810000000000000, 0x380FFFFFFFFFFFFF,
       0x36A0000000000000, 0x47EFFFFFE0000000, 0x47EFFFFFF0000000, 0x41DFFFFFFFC00000, 0xC1E0000000000000,
       0x41E0000000000000, 0x3FE0000000000000, 0xBFE0000000000000, 0x4004000000000000]


def widen(bits):
    """Bitgenau wie lfs, damit auch signalisierende NaN erhalten bleiben."""
    sign, exponent, fraction = bits >> 31, bits >> 23 & 0xFF, bits & 0x7FFFFF
    if exponent == 0xFF: return sign << 63 | 0x7FF << 52 | fraction << 29
    return struct.unpack(">Q", struct.pack(">d", struct.unpack(">f", struct.pack(">I", bits))[0]))[0]


def random_f32(rng, tame=False):
    exponent = rng.randrange(120, 136) if tame else rng.randrange(256)
    return rng.getrandbits(1) << 31 | exponent << 23 | rng.getrandbits(23)


def random_f64(rng):
    exponent = rng.choice((rng.randrange(2048), rng.randrange(870, 1160)))
    return rng.getrandbits(1) << 63 | exponent << 52 | rng.getrandbits(52)


def vectors(kind, rng):
    if kind == "int":
        rows = [(a, b, INTS[(i * 7 + j) % len(INTS)], (i + j) % 2 << 29 | (i % 3 == 0) << 31)
                for i, a in enumerate(INTS) for j, b in enumerate(INTS) if (i * 5 + j) % 4 == 0]
        rows += [tuple(rng.getrandbits(32) for _ in range(3)) + (rng.getrandbits(1) << 29,) for _ in range(60)]
        return [struct.pack(">4I", *row) for row in rows]
    if kind in ("f64", "f32"):
        pool = F64 if kind == "f64" else [widen(v) for v in F32]
        fresh = (lambda: random_f64(rng)) if kind == "f64" else (lambda: widen(random_f32(rng, rng.random() < 0.5)))
        rows = [(a, b, rng.choice(pool)) for a in pool for b in pool if rng.random() < 0.35]
        rows += [(fresh(), fresh(), fresh()) for _ in range(150)]
        return [struct.pack(">3Q", *row) for row in rows]
    if kind == "pair":
        rows = [tuple(rng.choice(F32) for _ in range(6)) for _ in range(220)]
        rows += [tuple(random_f32(rng, rng.random() < 0.7) for _ in range(6)) for _ in range(180)]
        return [struct.pack(">6I", *row) for row in rows]
    if kind == "raw":
        return [struct.pack(">Q", v) for v in (0, 2**64 - 1, 0x7F80FF0180007FFF, 0x3F800000C0000000, 0x000000017FC00001)] + \
               [rng.randbytes(8) for _ in range(24)]
    if kind == "store":
        small = [struct.unpack(">I", struct.pack(">f", v))[0] for v in
                 (0.5, -0.5, 1.5, -1.5, 127.0, 127.9, 128.0, -128.0, -129.0, 255.0, 255.5, 256.0, 32767.0, -32768.5, 65535.0, 65536.0, 1e9, -1e9)]
        return [struct.pack(">6I", rng.choice(F32 + small), rng.choice(small), 0, 0, 0, 0) for _ in range(60)] + \
               [struct.pack(">6I", v, rng.choice(F32), 0, 0, 0, 0) for v in F32]
    if kind == "int8":
        return [struct.pack(">8I", *(rng.choice(INTS) if rng.random() < 0.5 else rng.getrandbits(32) for _ in range(8)))
                + struct.pack(">I4x", rng.getrandbits(1) << 29) for _ in range(12)]
    if kind == "pair6":
        return [struct.pack(">12I", *(random_f32(rng, True) if rng.random() < 0.9 else rng.choice(F32) for _ in range(12)))
                for _ in range(12)]
    if kind == "f64x6":
        return [struct.pack(">6Q", *(widen(random_f32(rng, True)) if rng.random() < 0.5 else
                                     rng.getrandbits(1) << 63 | rng.randrange(1015, 1032) << 52 | rng.getrandbits(52)
                                     if rng.random() < 0.9 else rng.choice(F64) for _ in range(6))) for _ in range(12)]
    raise ValueError(kind)


# --- Rahmen: Eingaben laden, Befehl ausfuehren, Ergebnis ablegen (r3 = Eingabe, r4 = Ausgabe) ------
def frame(kind, body):
    if kind == "int":
        pre = [lwz(5, 0, 3), lwz(6, 4, 3), lwz(7, 8, 3), lwz(0, 12, 3), mtspr(XER, 0), li(0, 0), mtcr(0), li(8, 0x5A5A), li(9, 0)]
        post = [stw(8, 0, 4), stw(9, 4, 4), mfspr(0, XER), stw(0, 8, 4), mfcr(0), stw(0, 12, 4)]
    elif kind in ("f64", "f32"):
        pre = [lfd(1, 0, 3), lfd(2, 8, 3), lfd(3, 16, 3), li(0, 0), mtcr(0), x_form(63, 4, 0, 1, 72)]
        post = [stfd(4, 0, 4), mfcr(0), stw(0, 12, 4)]
    elif kind in ("pair", "store"):
        pre = [psq(56, f, 3, 0, 0, (f - 1) * 8) for f in (1, 2, 3)] + [li(0, 0), mtcr(0), x_form(4, 4, 0, 1, 72)]
        post = ([psq(60, 4, 4, 0, 0, 0)] if kind == "pair" else []) + [mfcr(0), stw(0, 12, 4)]
    elif kind == "raw":
        pre, post = [], [psq(60, 4, 4, 0, 0, 0)]
    elif kind == "int8":
        pre = [lwz(0, 32, 3), mtspr(XER, 0), li(0, 0), mtcr(0)] + [lwz(5 + i, i * 4, 3) for i in range(8)]
        post = [stw(5 + i, i * 4, 4) for i in range(8)] + [mfspr(0, XER), stw(0, 32, 4), mfcr(0), stw(0, 36, 4)]
    elif kind == "pair6":
        pre = [psq(56, f, 3, 0, 0, (f - 1) * 8) for f in range(1, 7)]
        post = [psq(60, f, 4, 0, 0, (f - 1) * 8) for f in range(1, 7)]
    elif kind == "f64x6":
        pre = [lfd(f, (f - 1) * 8, 3) for f in range(1, 7)]
        post = [stfd(f, (f - 1) * 8, 4) for f in range(1, 7)]
    return pre + body + post + [BLR]


def caller(base, targets):
    """Ruft mehrere Tests direkt auf: trifft Einbettung und zustandsfreie Aufrufe des Uebersetzers."""
    code = [0x9421FFE0, 0x7C0802A6, stw(0, 0x24, 1), stw(30, 0x18, 1), stw(31, 0x1C, 1), 0x7C7E1B78, 0x7C9F2378]
    for index, target in enumerate(targets):
        code += [0x7FC3F378, d_form(14, 4, 31, index * 16)]
        code.append(18 << 26 | (target - (base + len(code) * 4)) & 0x03FFFFFC | 1)
    return code + [lwz(0, 0x24, 1), lwz(30, 0x18, 1), lwz(31, 0x1C, 1), 0x7C0803A6, 0x38210020, BLR]


def build():
    rng = random.Random(20261226)
    code, tests, tables, data = [], [], {}, bytearray()

    def table(kind):
        if kind not in tables:
            rows = vectors(kind, rng)
            tables[kind] = (DATA + len(data), len(rows), len(rows[0]))
            data.extend(b"".join(rows))
            data.extend(bytes(-len(data) % 32))
        return tables[kind]

    def add(name, kind, words, qemu, both_modes):
        address = CODE + len(code) * 4
        code.extend(words)
        rows, count, stride = table(kind)
        tests.append(dict(name=name, kind=kind, address=address, rows=rows, count=count, stride=stride,
                          qemu=qemu, modes=2 if both_modes else 1,
                          carry=any(n in name for n in ("addme", "subfme")) or
                          any(w >> 26 == 31 and w >> 1 & 511 in (232, 234) for w in words)))
        return address

    singles = {}
    for name, body in integer_ops():
        singles[name] = add(name, "int", frame("int", body), True, False)
    for name, body in scalar_ops():
        for kind in ("f64", "f32"):
            singles[f"{name}/{kind}"] = add(f"{name}/{kind}", kind, frame(kind, body), True, True)
    for name, body in paired_ops():
        singles[name] = add(name, "pair", frame("pair", body), False, True)
    for name, way, body in quantized_ops():
        kind = "raw" if way == "load" else "store"
        add(name, kind, frame(kind, body), False, True)
    for index in range(260): add(f"folge_int_{index}", "int8", frame("int8", integer_sequence(rng)), True, False)
    for index in range(160): add(f"folge_ps_{index}", "pair6", frame("pair6", paired_sequence(rng)), False, True)
    for index in range(120): add(f"folge_fp_{index}", "f64x6", frame("f64x6", scalar_sequence(rng)), True, True)
    for kind, names in (("int", [n for n, _ in integer_ops() if not n.startswith(("l", "div"))]), ("pair", [n for n, _ in paired_ops()])):
        for index in range(40):
            chosen = rng.sample(names, 4)
            add(f"aufruf_{kind}_{index}:" + ",".join(chosen), kind,
                caller(CODE + len(code) * 4, [singles[n] for n in chosen]), kind == "int", kind == "pair")
    return code, tests, bytes(data)


def compile_driver(out, defines, name):
    objects = [str(out / f"{name}.o")]
    subprocess.run(["clang", "--target=powerpc-unknown-elf", "-mcpu=750", "-O1", "-ffreestanding", "-fno-builtin", *defines,
                    "-c", str(HERE / "driver.c"), "-o", objects[0]], check=True)
    linked = out / f"{name}.linked"
    subprocess.run(["ld.lld", "-m", "elf32ppc", f"-Ttext=0x{DRIVER:X}", "-e", "_start", "--oformat=binary",
                    *objects, "-o", str(linked)], check=True)
    return linked.read_bytes()


def write_dol(path, sections, entry):
    header, body = bytearray(0x100), bytearray()
    for slot, address, blob in sections:
        blob = blob + bytes(-len(blob) % 32)
        struct.pack_into(">I", header, slot * 4, 0x100 + len(body))
        struct.pack_into(">I", header, 0x48 + slot * 4, address)
        struct.pack_into(">I", header, 0x90 + slot * 4, len(blob))
        body += blob
    struct.pack_into(">I", header, 0xE0, entry)
    path.write_bytes(header + body)


def write_elf(path, segments, entry):
    head = b"\x7fELF" + bytes([1, 2, 1]) + bytes(9) + struct.pack(">HHIIIIIHHHHHH", 2, 20, 1, entry, 52, 0, 0, 52, 32, len(segments), 0, 0, 0)
    table, body, offset = b"", b"", 0x1000
    for address, blob, memory, flags in segments:
        table += struct.pack(">8I", 1, offset, address, address, len(blob), memory, flags, 0x1000)
        body += blob + bytes(-len(blob) % 0x1000)
        offset = 0x1000 + len(body)
    path.write_bytes((head + table).ljust(0x1000, b"\0") + body)
    path.chmod(0o755)


def main(out):
    out.mkdir(parents=True, exist_ok=True)
    code, tests, data = build()
    index = DATA + len(data)
    blob = data + struct.pack(">I", len(tests)) + b"".join(
        struct.pack(">6I", t["address"], t["rows"], t["count"], t["stride"], t["modes"], t["qemu"]) for t in tests)
    text = struct.pack(f">{len(code)}I", *code)
    records = sum(t["count"] * t["modes"] for t in tests)
    assert CODE + len(text) < DATA and DATA + len(blob) < DRIVER and OUT + records * RECORD < 0x81700000, records
    defines = [f"-DINDEX=0x{index:X}u", f"-DOUTPUT=0x{OUT:X}u"]
    write_dol(out / "test.dol", [(0, CODE, text), (1, DRIVER, compile_driver(out, defines, "dolphin")), (7, DATA, blob)], DRIVER)
    write_elf(out / "test.elf", [(CODE & ~0xFFF, text.rjust(len(text) + (CODE & 0xFFF), b"\0"), len(text), 5), (DATA, blob, len(blob), 4),
                                 (DRIVER, qemu := compile_driver(out, [*defines, "-DQEMU"], "qemu"), len(qemu), 5),
                                 (OUT, b"", records * RECORD, 6)], DRIVER)
    (out / "tests.json").write_text(json.dumps(tests))
    (out / "data.bin").write_bytes(blob)
    (out / "MAP.txt").write_text("".join(f"{t['address']:08x} t{i}\n" for i, t in enumerate(tests)))
    (out / "recomp.yml").write_text(f"""schema_version: 1
workspace_root: .
project: {{id: cputest, display_name: CPU-Test}}
memory: {{base: 0x80000000, size: 0x01800000, sda_base: 0x80700000, sda2_base: 0x80710000}}
inputs: {{dol: {{path: test.dol}}}}
translation: {{function_map: {{path: MAP.txt}}, allow_unsupported_instructions: false}}
runtime: {{native_abi_directories: []}}
output: {{root: generated, functions: functions, runtime_config: RuntimeConfig.h, data_initializer: data.cpp, base_manifest: base.json}}
""")
    (out / "table.inc").write_text("".join(f"T(func_{t['address']:08X})\n" for t in tests))
    print(f"{len(tests)} Tests, {records} Ergebnisse, {len(code)} Befehle")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
