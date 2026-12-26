#!/usr/bin/env python3
"""Kompiliert den gesamten uebersetzten Code gebuendelt und prueft das Ergebnis.

Aufruf: compile_translated.py <Projektausgabe, z. B. work/rzzp8p> [Jobs]
Belegt: jede Funktion kompiliert und liegt genau einmal in den Objektdateien. Es wird nichts gestartet.
"""
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

RUNTIME = Path(__file__).resolve().parent.parent / "engine/wiicompiled/runtime/include"
# Dieselben Schalter wie runtime/cmake/PublicProducts.cmake fuer uebersetzten Code.
FLAGS = ["-std=c++20", "-O2", "-march=x86-64-v3", "-fno-fast-math", "-ffp-contract=off", "-fno-slp-vectorize", "-w"]
BATCH = 50


def compile_batch(job):
    source, target, includes = job
    run = subprocess.run(["clang++", *FLAGS, *includes, "-c", str(source), "-o", str(target)],
                         capture_output=True, text=True)
    return source, run.returncode, run.stderr


def main(root, jobs):
    root = root.resolve()
    functions = sorted((root / "generated/functions").glob("func_*.cpp"))
    if not functions:
        sys.exit("keine uebersetzten Funktionen gefunden")
    out = root / "batch"
    out.mkdir(exist_ok=True)
    includes = [f"-I{RUNTIME}", f"-I{RUNTIME / 'guest_abi'}", f"-I{root / 'generated'}"]
    work = []
    for start in range(0, len(functions), BATCH):
        source = out / f"b{start // BATCH:04d}.cpp"
        source.write_text("".join(f'#include "{path}"\n' for path in functions[start:start + BATCH]))
        work.append((source, source.with_suffix(".o"), includes))

    began = time.time()
    failed = []
    with ThreadPoolExecutor(jobs) as pool:
        for source, code, errors in pool.map(compile_batch, work):
            if code:
                failed.append(source)
                print(f"FEHLER {source.name}\n{errors[:2000]}")
    print(f"{len(functions)} Funktionen, {len(work)} Buendel, {len(failed)} fehlgeschlagen, {time.time() - began:.0f} s")
    if failed:
        return 1

    defined, needed, twice = set(), set(), set()
    listing = subprocess.run(["nm", "-P", *(str(job[1]) for job in work)], capture_output=True, text=True, check=True)
    for line in listing.stdout.splitlines():
        parts = line.split()
        if len(parts) < 2 or len(parts[1]) != 1:
            continue
        if parts[1] == "U":
            needed.add(parts[0])
        elif parts[1] in "TDBR":
            if parts[0] in defined:
                twice.add(parts[0])
            defined.add(parts[0])
    wanted = {path.stem[5:].upper() for path in functions}
    found = {m[1].upper() for name in defined if (m := re.search(r"func_([0-9A-Fa-f]{8})", name))}
    missing = sorted(wanted - found)
    open_guest = sorted(n for n in needed - defined if re.search(r"func_[0-9A-Fa-f]{8}", n))
    open_host = sorted(n for n in needed - defined if n not in open_guest)
    print(f"ohne Symbol: {len(missing)} {missing[:5]}")
    print(f"doppelt: {len(twice)} {sorted(twice)[:5]}")
    print(f"offene Spielfunktionen: {len(open_guest)} {open_guest[:5]}")
    print(f"offene Laufzeitsymbole: {len(open_host)}")
    (root / "open_symbols.txt").write_text("\n".join(open_host) + "\n")
    return 1 if missing or twice or open_guest else 0


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    sys.exit(main(Path(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) == 3 else 8))
