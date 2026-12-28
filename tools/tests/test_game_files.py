"""Prüft die Seite "Spieldateien": Dateiliste der Disc gegen den Ordner, mit selbst gebauter Disc."""
import struct, subprocess, tempfile, unittest
from pathlib import Path

RUNTIME = Path(__file__).resolve().parents[2] / "engine/wiicompiled/runtime"


def file_list(entries):
    """entries: (ist Ordner, Name, Größe oder Nummer hinter dem letzten Eintrag)"""
    names, table = b"", struct.pack(">III", 1 << 24, 0, len(entries) + 1)
    for folder, name, size in entries:
        table += struct.pack(">III", folder << 24 | len(names), 0, size)
        names += name.encode() + b"\0"
    return table + names


class GameFiles(unittest.TestCase):
    def test_check(self):
        with tempfile.TemporaryDirectory() as tmp:
            program, disc = Path(tmp) / "test", Path(tmp) / "disc"
            subprocess.run(["clang++", "-std=c++20", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-g", f"-I{RUNTIME}/include",
                            str(RUNTIME / "tests/game_files_tests.cpp"), str(RUNTIME / "src/game_files.cpp"), "-o", str(program)], check=True)
            show = lambda: subprocess.run([program, disc], capture_output=True, text=True, check=True, timeout=20).stdout.strip()
            self.assertEqual(show(), "0 0 0 0 0")
            (disc / "sys").mkdir(parents=True); (disc / "files/a/b").mkdir(parents=True)
            (disc / "sys/boot.bin").write_bytes(b"RZZP8P\0\1" + bytes(24))
            # a/one, a/b/two, three: hinter den Ordnern geht es oben weiter
            (disc / "sys/fst.bin").write_bytes(file_list([(1, "a", 5), (0, "one", 3), (1, "b", 5), (0, "two", 4), (0, "three", 0)]))
            for name, size in {"a/one": 3, "a/b/two": 4, "three": 0}.items(): (disc / "files" / name).write_bytes(bytes(size))
            self.assertEqual(show(), "RZZP8P 1 1 3 0 0")
            (disc / "files/a/b/two").write_bytes(b"x")
            self.assertEqual(show(), "RZZP8P 1 1 3 0 1 files/a/b/two")
            (disc / "files/a/one").unlink()
            self.assertEqual(show(), "RZZP8P 1 1 3 1 1 files/a/one")
            good = (disc / "sys/fst.bin").read_bytes()
            for broken in (good[:20], b"\xff" * 64, good[:-1], b""):
                (disc / "sys/fst.bin").write_bytes(broken)
                self.assertEqual(show(), "RZZP8P 1 0 0 0 0")


if __name__ == "__main__": unittest.main()
