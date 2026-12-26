#!/usr/bin/env python3
"""Schreibt aus der symbols.txt von decomp-toolkit die Funktionsliste fuer den Uebersetzer.

Aufruf: make_function_map.py <symbols.txt> <MAP.txt>
"""
import re
import sys

LINE = re.compile(r"(\S+) = \S+?:0x([0-9A-Fa-f]{8}); // type:function\b")


def function_map(lines):
    found = {}
    for line in lines:
        match = LINE.match(line)
        if match:
            found.setdefault(int(match[2], 16), match[1])
    return [f"{address:08x} {name}" for address, name in sorted(found.items())]


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], encoding="utf-8") as source:
        rows = function_map(source)
    if not rows:
        sys.exit("keine Funktionen gefunden")
    with open(sys.argv[2], "w", encoding="utf-8") as target:
        target.write("\n".join(rows) + "\n")
    print(f"{len(rows)} Funktionen")
