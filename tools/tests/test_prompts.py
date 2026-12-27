"""Tastensymbole: jedes Symbol ist sichtbar und eindeutig, und die Tabelle der Stellen im Spiel passt in ihre Texturen."""
import collections, os, re, subprocess, tempfile, unittest
WURZEL = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
KOPF = os.path.join(WURZEL, "engine/wiicompiled/runtime/include")


class Tastensymbole(unittest.TestCase):
    def test_zeichnen(self):
        with tempfile.TemporaryDirectory() as ordner:
            programm = os.path.join(ordner, "t")
            quelle = os.path.join(WURZEL, "tools/tests/prompt_glyphs_test.cpp")
            subprocess.run(["clang++", "-std=c++20", "-O1", "-I" + KOPF, quelle, "-o", programm], check=True)
            lauf = subprocess.run([programm], capture_output=True, text=True)
            self.assertEqual(lauf.returncode, 0, lauf.stdout)

    def test_tabelle(self):
        sprachen, name = collections.defaultdict(list), None
        with open(os.path.join(KOPF, "prompt_sprites.inc"), encoding="utf-8") as datei:
            for zeile in datei:
                if m := re.match(r"// (core_\w+)\.idd", zeile): name = m[1]
                if m := re.match(r"\{(0x[0-9A-F]+)ull, Slot::(\w+), (\d+), (\d+), (\d+), (\d+)\}", zeile):
                    sprachen[name].append((m[1], m[2], *map(int, m.groups()[2:])))
        self.assertEqual(sorted(sprachen), ["core_fr", "core_it", "core_sp", "core_us"])
        for name, stellen in sprachen.items():
            self.assertEqual(len(stellen), 16, name)
            self.assertEqual(sorted(s[1] for s in stellen), sorted(s[1] for s in sprachen["core_us"]), name)
            for bogen, art, x, y, breite, hoehe in stellen:
                self.assertTrue(x + breite <= 1024 and y + hoehe <= 1024, (name, art))
            for i, a in enumerate(stellen):   # keine zwei Stellen uebereinander
                for b in stellen[i + 1:]:
                    frei = a[2] + a[4] <= b[2] or b[2] + b[4] <= a[2] or a[3] + a[5] <= b[3] or b[3] + b[5] <= a[3]
                    self.assertTrue(a[0] != b[0] or frei, (name, a, b))


if __name__ == "__main__":
    unittest.main()
