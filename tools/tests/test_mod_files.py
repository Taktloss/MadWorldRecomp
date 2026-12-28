"""Baut die Mod-Logik ohne Spiel und fuettert sie mit guten und boesartigen ZIP-Dateien."""
import subprocess, tempfile, unittest, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RUNTIME = ROOT / "engine/wiicompiled/runtime"


def zipped(path, files, method=zipfile.ZIP_DEFLATED):
    with zipfile.ZipFile(path, "w", method) as z:
        for name, data in files.items(): z.writestr(zipfile.ZipInfo(name) if method is None else name, data)


class ModFiles(unittest.TestCase):
    def test_folders_and_zips(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp); mods = tmp / "mods"
            (mods / "b_folder/textures/deep").mkdir(parents=True); (mods / "b_folder/textures/deep/TEX1_8x8_aa_14.dds").write_bytes(b"d")
            (mods / "empty_mod").mkdir(); (mods / ".hidden/files").mkdir(parents=True); (mods / "readme.txt").write_text("x")
            zipped(mods / "good.zip", {"mod.json": '{"name": "Good mod", "author": "Someone"}', "textures/tex1_8x8_aa_14.png": b"p", "files/big.bin": b"x" * 300000})
            with zipfile.ZipFile(mods / "good.zip", "a", zipfile.ZIP_STORED) as z: z.writestr("files/stored.txt", "stored")
            zipped(mods / "inner_folder.zip", {"My Mod/files/a.bin": b"a"})
            zipped(mods / "escape.zip", {"files/../../../outside.txt": b"no"})
            zipped(mods / "absolute.zip", {"/files/outside.txt": b"no"})
            whole = (mods / "good.zip").read_bytes()
            (mods / "damaged.zip").write_bytes(whole[:len(whole) // 2])
            (mods / "no_zip.zip").write_bytes(b"hello")
            with zipfile.ZipFile(mods / "wrong_sum.zip", "w", zipfile.ZIP_STORED) as z: z.writestr("files/a.bin", "correct")
            data = (mods / "wrong_sum.zip").read_bytes(); (mods / "wrong_sum.zip").write_bytes(data.replace(b"correct", b"changed"))
            zipped(mods / "old_names.zip", {"textures/AAAA.png": b"p"})
            data = (mods / "old_names.zip").read_bytes(); (mods / "old_names.zip").write_bytes(data.replace(b"AAAA", b"gr\x81n"))
            (mods / "json_folder/mod.json").mkdir(parents=True); (mods / "json_folder/files").mkdir()
            program = tmp / "test"
            subprocess.run(["clang++", "-std=c++20", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-g", f"-I{RUNTIME}/include", str(RUNTIME / "tests/mod_files_tests.cpp"),
                            str(RUNTIME / "src/mod_files.cpp"), "-lz", "-o", str(program)], check=True)
            result = subprocess.run([program, mods], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == "__main__": unittest.main()
