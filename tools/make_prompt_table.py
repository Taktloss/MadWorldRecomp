#!/usr/bin/env python3
"""Wo in MadWorlds Symboltafeln die Wii-Tasten liegen: Ausgabe ist nur eine Liste von Prüfsummen und Rechtecken.

Die vier Sprachpakete etc/core_*.idd enthalten dieselben 546 Bilder mit denselben Nummern, aber an anderen Stellen.
make_prompt_table.py [work/disc/files/etc] [Ziel]
"""
import os
import struct
import sys

import xxhash

TEXTURES, SPRITES = 0x1000, 0x1953F4  # Abschnitte TPL und UT, in allen vier Paketen gleich
COUNT = 546
SLOTS = {1: "SmallA", 2: "SmallB", 42: "Plus", 43: "Minus", 44: "Stick", 47: "A", 49: "B", 50: "Cross", 51: "C", 52: "CrossUpDown",
         53: "CrossUp", 54: "Z", 64: "Remote", 65: "Remote", 66: "Nunchuk", 67: "Nunchuk"}


def rows(data):
    """(Prüfsumme der Textur, Bildnummer, x, y, Breite, Höhe) für alle Bilder in SLOTS."""
    if data[:4] != b"IDD\0" or data[TEXTURES:TEXTURES + 4] != b"\0\x20\xaf\x30":
        raise ValueError("kein bekanntes core-Paket")
    pages = []
    count, table = struct.unpack_from(">2I", data, TEXTURES + 4)
    for page in range(count):
        image, = struct.unpack_from(">I", data, TEXTURES + table + 8 * page)
        height, width, form, offset = struct.unpack_from(">2H2I", data, TEXTURES + image)
        texels = data[TEXTURES + offset:TEXTURES + offset + width * height // 2] if form == 8 else b""
        pages.append((width, height, xxhash.xxh3_128_intdigest(texels) & (1 << 64) - 1))
    first = SPRITES + struct.unpack_from(">H", data, SPRITES + 6)[0]
    for number in range(COUNT):
        index, page, left, top, right, bottom = struct.unpack_from(">2H4f", data, first + 20 * number)
        if index != number:
            raise ValueError(f"Bild {number}: Nummer {index}")
        if number in SLOTS:
            width, height, digest = pages[page]
            box = [left * width, top * height, right * width, bottom * height]
            if any(value != int(value) for value in box):
                raise ValueError(f"Bild {number}: krumme Ränder {box}")
            x, y, x2, y2 = map(int, box)
            yield digest, number, x, y, x2 - x, y2 - y


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else "work/disc/files/etc"
    target = sys.argv[2] if len(sys.argv) > 2 else "engine/wiicompiled/runtime/include/prompt_sprites.inc"
    with open(target, "w") as out:
        out.write("// Von tools/make_prompt_table.py erzeugt: Prüfsumme der Textur, Symbol, x, y, Breite, Höhe\n")
        for language in ("us", "fr", "it", "sp"):
            out.write(f"// core_{language}.idd\n")
            with open(os.path.join(root, f"core_{language}.idd"), "rb") as file:
                for digest, number, *box in sorted(rows(file.read())):
                    out.write(f"{{0x{digest:016X}ull, Slot::{SLOTS[number]}, {', '.join(map(str, box))}}}, // {number}\n")


if __name__ == "__main__":
    main()
