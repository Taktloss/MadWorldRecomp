import os, sqlite3, sys, tempfile, unittest
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from make_shader_seed import lese, sammle, schreibe
def z(h, bild, v=1, t=1): return (t, h, v, 2, b"xy", bild)
def q(*zeilen): return {(x[0], x[1]): x for x in zeilen}
class Liste(unittest.TestCase):
    def test_vereint_mit_fruehestem_bild(self): self.assertEqual(sammle([q(z(1, 9), z(2, 5)), q(z(1, 3))]), [z(1, 3), z(2, 5)])
    def test_unbenutzte_alte_fallen_weg(self):
        alt = q(z(1, 50), z(2, 50)); self.assertEqual(sammle([q(z(1, 50), z(2, 7), z(3, 8))], alt), [z(2, 7), z(3, 8)])
    def test_nur_neueste_version(self): self.assertEqual(sammle([q(z(1, 1, v=1), z(2, 1, v=2))]), [z(2, 1, v=2)])
    def test_leer(self): self.assertEqual(sammle([{}]), [])
    def test_datei(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "a.db"); schreibe(p, [z(1, 3), z(-5, 4)]); self.assertEqual(lese(p), q(z(1, 3), z(-5, 4)))
            self.assertEqual(sqlite3.connect(p).execute("select value from aurora_schema").fetchall(), [(1,)])
if __name__ == "__main__": unittest.main()
