#!/usr/bin/env python3
"""Prueft, ob enemyRSO.rso vorab gegen main.dol gebunden werden kann (nur Analyse, schreibt nichts).

Aufruf: rso_report.py <enemyRSO.rso> <Jack.sel> <symbols.txt von dtk>
"""
import collections, re, struct, sys

R = {0: "NONE", 1: "ADDR32", 4: "ADDR16_LO", 5: "ADDR16_HI", 6: "ADDR16_HA", 10: "REL24", 11: "REL14"}

def parse(path):
    b = open(path, "rb").read()
    h = struct.unpack(">8I4B13I", b[:0x58])
    keys = ("next prev nsec secoff nameoff namesize version bss s_prolog s_epilog s_unres s_bss prolog epilog unres "
            "int_off int_size ext_off ext_size exp_off exp_size exp_names imp_off imp_size imp_names").split()
    d = dict(zip(keys, h)); d["data"] = b
    d["sections"] = [struct.unpack_from(">2I", b, d["secoff"] + 8 * i) for i in range(d["nsec"])]
    text = lambda o: b[o:b.index(b"\0", o)].decode()
    d["exports"] = {text(d["exp_names"] + n): (s, o) for n, o, s, _ in struct.iter_unpack(">4I", b[d["exp_off"]:d["exp_off"] + d["exp_size"]])}
    d["imports"] = [text(d["imp_names"] + n) for n, _, _ in struct.iter_unpack(">3I", b[d["imp_off"]:d["imp_off"] + d["imp_size"]])]
    d["rel"] = lambda k: list(struct.iter_unpack(">3I", b[d[k + "_off"]:d[k + "_off"] + d[k + "_size"]]))
    return d

rso, sel = parse(sys.argv[1]), parse(sys.argv[2])
sym = {m[1]: int(m[2], 16) for m in (re.match(r"(\S+) = \S+?:0x([0-9A-F]+);", l) for l in open(sys.argv[3])) if m}
internal, external = rso["rel"]("int"), rso["rel"]("ext")
name = lambda rs: dict(collections.Counter(R.get(i & 255, i & 255) for _, i, _ in rs))
print("interne Relokationen", len(internal), name(internal))
print("externe Relokationen", len(external), name(external))
imp = rso["imports"]
own = [n for n in imp if n in rso["exports"]]
insel = [n for n in imp if n in sel["exports"]]
left = [n for n in imp if n not in sel["exports"] and n not in rso["exports"]]
print("Importe", len(imp), "| in Jack.sel", len(insel), "| im RSO selbst", len(own), "| weder noch", len(left))
print("Rest:", [(n, hex(sym[n]) if n in sym else "UNBEKANNT") for n in left])
print("sel-Namen mit Adresse in symbols.txt:", sum(n in sym for n in sel["exports"]), "/", len(sel["exports"]))
