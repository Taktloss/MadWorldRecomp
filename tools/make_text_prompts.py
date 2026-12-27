#!/usr/bin/env python3
"""Wo in MadWorlds Texten die Wii-Tasten genannt werden: Ausgabe sind nur Prüfsummen, Stellen und freie Plätze.

Jedes Textpaket case*/idpac_*.dat hat eine eigene Schrift, deren Zeichen in beliebiger Folge nummeriert sind. Die Zeichen
werden deshalb an ihrem Bild erkannt, verglichen mit dem Alphabet eines Pakets, das von Hand abgelesen ist.
make_text_prompts.py [work/disc/files] [Ziel]    Prüfung: gibt Texte aus, die Tasten nennen, aber nicht erfasst sind
"""
import collections
import glob
import os
import re
import struct
import sys

import numpy as np
import xxhash
from PIL import Image

REFERENCE = "case1/idpac_c104_us.dat"
ALPHABET = ("POINTLEVBUSarn,RAKDGCMW!!X:umy'H\"F&JYQileks-odtgchwf.pbv?q$xzjZ+'"
            "HITBULWERAN!G3MSKOVFY5OPD6C1.2'EATHWCLNGOMPDF")
SPACE, NEWLINE, END, GLYPH = 0x8001, 0x8000, 0x8002, 0x1000
WITH_ARGUMENT = {0x8010, 0x8070, 0x8071, 0x8073, 0x8090, 0x8094, 0x8096}
CELL = 28  # Kantenlänge eines Symbols auf dem Schriftbogen

# "_" steht für Leerzeichen oder Zeilenumbruch, "." für Buchstaben mit Akzent. Die längere Wendung zuerst.
PHRASES = [(re.compile(pattern.replace("_", "[ /]+")), slot) for pattern, slot in (
    (r"up_on_the_\+Control_Pad", "CrossUp"), (r"\+Control_Pad", "Cross"),
    (r"vers_le_haut_sur_la_manette_\+", "CrossUp"), (r"manette_\+", "Cross"),
    (r"su_sulla_pulsantiera_\+", "CrossUp"), (r"pulsantiera_\+", "Cross"),
    (r"la_cruz_de_control_hacia_arriba", "CrossUp"), (r"cruz_de_control", "Cross"),
    (r"Wii_Remote|[Tt].l.commande_Wii|[Tt]elecomando_Wii|[Mm]ando_de_Wii", "Remote"), (r"Nunchuk", "Nunchuk"),
    (r"([ABCZ])_Button|(?:[Bb]outon|[Pp]ulsante|[Bb]ot.n)_([ABCZ])(?![a-z])", None),
    (r"\b([AB])(?=_Finish|_and_B_Finish)|(?<=finale[ /])([AB])\b", None))]
# Den Nunchuk schwingt man, eine Taste drückt man: Statt der ganzen Wendung stehen eigene Wörter vor dem Symbol.
PRESS = [(re.compile(pattern.replace("_", "[ /]+")), words) for pattern, words in (
    (r"swing([ /]+)the_Nunchuk", r"press\1the "),
    (r"Balance([ /]+)simplement_le_Nunchuk", r"Appuie\1simplement sur "), (r"balance_le_Nunchuk", "appuie sur "),
    (r"far_oscillare_il_Nunchuk", "/premere "), (r"fai_oscillare_il_Nunchuk", "premi "),
    (r"mover_r.pidamente_el_Nunchuk", "pulsar/"), (r"mueve_el_Nunchuk", "pulsa "))]
SUSPICIOUS = re.compile(r"[Bb]utton|bouton|pulsant|[Bb]ot.n|Wii|unchuk|cruz|manette|mando ", re.S)


def section(data, name, start=0x20):
    while start + 8 <= len(data):
        if data[start:start + 4] == name:
            return start + 0x20
        size, = struct.unpack_from(">I", data, start + 4)
        if not data[start:start + 3].isalpha():
            break
        start += size + 0x20
    return None


def messages(data, start):
    count, = struct.unpack_from(">I", data, start)
    for i in range(count):
        number, offset, length = struct.unpack_from(">3I", data, start + 8 + 12 * i)
        yield number, data[start + offset:start + offset + length]


class Font:
    """Schriftbogen (CI4 mit Palette) und Rechtecke der Zeichen."""

    def __init__(self, data, start):
        _, texture, self.count = struct.unpack_from(">3I", data, start)
        texture += start
        images, table = struct.unpack_from(">2I", data, texture + 4)
        image, palette = struct.unpack_from(">2I", data, texture + table)
        self.height, self.width, form, offset = struct.unpack_from(">2H2I", data, texture + image)
        if images != 1 or form != 8:
            raise ValueError("unbekannter Schriftbogen")
        texels = np.frombuffer(data, np.uint8, self.width * self.height // 2, texture + offset)
        self.digest = xxhash.xxh3_128_intdigest(texels.tobytes()) & (1 << 64) - 1
        nibbles = np.stack([texels >> 4, texels & 15], -1).reshape(self.height // 8, self.width // 8, 8, 8)
        indices = nibbles.swapaxes(1, 2).reshape(self.height, self.width)
        entries, _, form, offset = struct.unpack_from(">2H2I", data, texture + palette)
        colours = np.array([self.light(form, c) for c in struct.unpack_from(f">{entries}H", data, texture + offset)] + [0] * 16)
        self.picture = colours[indices]
        self.boxes = []
        for i in range(self.count):
            left, top, right, bottom = struct.unpack_from(">4f", data, start + 16 + 20 * i)
            self.boxes.append([round(v) for v in (left * self.width, top * self.height, right * self.width, bottom * self.height)])

    @staticmethod
    def light(form, colour):
        """Helligkeit mal Deckkraft: der weiße Kern eines Zeichens ohne den schwarzen Rand."""
        if form == 0:
            return (colour & 255) * (colour >> 8) // 255
        if form == 2 and colour & 0x8000:
            return (colour >> 5 & 31) * 255 // 31
        if form == 2:
            return (colour >> 4 & 15) * 17 * (colour >> 12 & 7) // 7
        raise ValueError("unbekannte Palette")

    def shape(self, i):
        left, top, right, bottom = self.boxes[i]
        cell = self.picture[top:bottom, left:right]
        ys, xs = np.nonzero(cell > 120)
        if len(ys) == 0:
            return None
        core = cell[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
        small = np.asarray(Image.fromarray(core.astype(np.uint8)).resize((20, 20)), float) / 255
        return small, core.shape[0], core.shape[1], ys.min() / cell.shape[0]

    def free_cells(self, wanted):
        used = np.zeros((self.height, self.width), bool)
        for left, top, right, bottom in self.boxes:
            used[max(top - 2, 0):bottom + 2, max(left - 2, 0):right + 2] = True
        found, step = [], CELL + 4
        for top in range(2, self.height - CELL - 1, 2):
            for left in range(2, self.width - CELL - 1, 2):
                if len(found) == wanted:
                    return found
                if not used[top:top + CELL, left:left + CELL].any():
                    used[top - 2:top - 2 + step, left - 2:left - 2 + step] = True
                    found.append((left, top))
        raise ValueError("kein Platz auf dem Schriftbogen")


def recognise(font, reference):
    letters = []
    for i in range(font.count):
        shape = font.shape(i)
        if shape is None:
            letters.append(" ")
            continue
        small, height, width, top = shape
        letters.append(min((np.abs(small - s).mean() + .03 * (abs(height - h) + abs(width - w)) + .3 * abs(top - t), letter)
                           for letter, (s, h, w, t) in reference)[1])
    return letters


def decode(raw, letters):
    """Lesbarer Text und zu jedem Buchstaben seine Stelle in Zeichen; Zeilenumbruch ist "/"."""
    codes, text, places, i = struct.unpack(f">{len(raw) // 2}H", raw), "", [], 0
    while i < len(codes) and codes[i] != END:
        code = codes[i]
        letter = {SPACE: " ", NEWLINE: "/"}.get(code) or (letters[code - GLYPH] if GLYPH <= code < GLYPH + len(letters) else "")
        if letter:
            text += letter
            places.append(i)
        i += 2 if code in WITH_ARGUMENT else 1
    return text, places


def find(text):
    """(Anfang, Ende, Symbol) ohne Überlappung, in Textreihenfolge."""
    found = [(match.start(), match.end(), "Nunchuk") for pattern, _ in PRESS for match in pattern.finditer(text)]
    for pattern, slot in PHRASES:
        for match in pattern.finditer(text):
            if all(match.end() <= start or match.start() >= end for start, end, _ in found):
                found.append((match.start(), match.end(), slot or next(g for g in match.groups() if g)))
    return sorted(found)


def words(phrase):
    """Die eigenen Wörter vor dem Symbol; leer, wenn nur der Name der Taste ersetzt wird."""
    return next((match.expand(own) for pattern, own in PRESS if (match := pattern.fullmatch(phrase))), "")


def usual_codes(texts, letters):
    """Zu jedem Buchstaben das häufigste Zeichen aus der Schrift des Fließtextes: "p" und "ç" sehen sich für die Erkennung gleich."""
    counts = collections.defaultdict(collections.Counter)
    for raw in texts:
        codes = struct.unpack(f">{len(raw) // 2}H", raw)
        text, places = decode(raw, letters)
        for i, letter in enumerate(text):
            if letter.isalpha() and (text[i - 1:i].islower() or text[i + 1:i + 2].islower()):
                counts[letter][codes[places[i]]] += 1
    return {" ": SPACE, "/": NEWLINE} | {letter: count.most_common(1)[0][0] for letter, count in counts.items()}


def fnv(raw):
    value = 0xCBF29CE484222325
    for byte in raw:
        value = (value ^ byte) * 0x100000001B3 & (1 << 64) - 1
    return value


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else "work/disc/files"
    target = sys.argv[2] if len(sys.argv) > 2 else "engine/wiicompiled/runtime/include/text_prompts.inc"
    with open(os.path.join(root, REFERENCE), "rb") as file:
        data = file.read()
    font = Font(data, section(data, b"MTD\0"))
    if font.count != len(ALPHABET):
        raise ValueError("das Vergleichsalphabet passt nicht zur Schrift")
    reference = [(letter, font.shape(i)) for i, letter in enumerate(ALPHABET)]
    sheets, rows, seen = {}, [], {}
    for path in sorted(glob.glob(os.path.join(root, "case*/idpac_*_??.dat"))):
        with open(path, "rb") as file:
            data = file.read()
        text_at, font_at = section(data, b"MSD\0"), section(data, b"MTD\0")
        if text_at is None or font_at is None or struct.unpack_from(">I", data, font_at + 8)[0] == 0:
            continue
        name, hits = os.path.basename(path), []
        try:
            font = Font(data, font_at)
        except ValueError as error:
            print(f"übersprungen: {name}: {error}")
            continue
        letters = recognise(font, reference)
        usual = usual_codes([raw for _, raw in messages(data, text_at)], letters)
        for number, raw in messages(data, text_at):
            text, places = decode(raw, letters)
            found = find(text)
            rest = "".join(c if not any(a <= i < b for a, b, _ in found) else "#" for i, c in enumerate(text))
            if SUSPICIOUS.search(rest):
                print(f"nicht erfasst: {name} {number}: {rest}")
            if found and "-v" in sys.argv:
                print(name, number, rest)
            hits += [(fnv(raw), places[a], places[b - 1] - places[a] + 1, slot, "/" in text[a:b],
                      tuple(usual[c] for c in words(text[a:b]))) for a, b, slot in found]
        if not hits:
            continue
        slots = sorted({hit[3] for hit in hits})
        cells = dict(zip(slots, font.free_cells(len(slots))))
        sheets.setdefault(font.digest, (name, cells))
        if sheets[font.digest][1] != cells:
            raise ValueError(f"{name}: gleicher Schriftbogen mit anderen Symbolen")
        for digest, *where in hits:
            if seen.setdefault((digest, where[0]), (font.digest, *where)) != (font.digest, *where):
                raise ValueError(f"{name}: gleiche Prüfsumme für verschiedene Texte")
        rows.append((name, list(dict.fromkeys(hits)), cells))
    with open(target, "w") as out:
        out.write("// Von tools/make_text_prompts.py erzeugt.\n#ifdef TEXT_PROMPT_CELL // Schriftbogen, Symbol, freier Platz x, y\n")
        for digest, (name, cells) in sheets.items():
            for slot, (x, y) in cells.items():
                out.write(f"TEXT_PROMPT_CELL(0x{digest:016X}ull, {slot}, {x}, {y}) // {name}\n")
        out.write("#endif\n#ifdef TEXT_PROMPT // Text, erste Stelle, Länge, Symbol, Zeilenumbruch darin, Platz x, y; TEXT_PHRASE: mit eigenen Wörtern davor\n")
        for name, hits, cells in rows:
            out.write(f"// {name}\n")
            for digest, start, length, slot, newline, own in hits:
                x, y = cells[slot]
                if own:
                    out.write(f"TEXT_PHRASE(0x{digest:016X}ull, {start}, {length}, {slot}, {x}, {y}, {', '.join(f'0x{c:04X}' for c in own)})\n")
                    continue
                out.write(f"TEXT_PROMPT(0x{digest:016X}ull, {start}, {length}, {slot}, {str(newline).lower()}, {x}, {y})\n")
        out.write("#endif\n")
    print(len(sheets), "Schriftbögen,", sum(len(hits) for _, hits, _ in rows), "Stellen")


if __name__ == "__main__":
    main()
