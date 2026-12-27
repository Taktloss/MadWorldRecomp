import os, sys, unittest
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from check_audio import bericht, luecken
R = 32000
def ton(s=2): t = np.arange(R * s) / R; return np.repeat((8000 * np.sin(2 * np.pi * 441.3 * t + .3)).astype("<i2")[:, None], 2, 1)
class Ton(unittest.TestCase):
    def test_sauber(self): self.assertEqual(luecken(ton(), R), [])
    def test_aussetzer(self):
        x = ton(); x[R:R + 480] = 0; l = luecken(x, R)
        self.assertEqual(len(l), 1); self.assertAlmostEqual(l[0][0], 1, 2); self.assertAlmostEqual(l[0][1], 15, 0)
    def test_kurz(self): x = ton(); x[R:R + 14] = 0; self.assertEqual(len(luecken(x, R)), 1)   # 0,4 ms, so kurz waren die echten
    def test_pause(self): x = ton(); x[R // 2:R] = 0; self.assertEqual(luecken(x, R), [])   # halbe Sekunde Stille ist kein Aussetzer
    def test_stille(self): self.assertEqual(bericht(np.zeros((R * 2, 2), "<i2"), R)[0][0][3], 0)
if __name__ == "__main__": unittest.main()
