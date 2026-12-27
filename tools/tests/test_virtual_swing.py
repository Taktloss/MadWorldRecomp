"""Schwuenge der virtuellen Fernbedienung: schnelles Druecken darf keine verlieren."""
import os, subprocess, tempfile, unittest
WURZEL = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
QUELLE = r"""
#include "virtual_swing.h"
#include <cstdio>
#include <cstdlib>
using Wiimote::SwingQueue; using Wiimote::Vec3;
float Kraft(Vec3 a, float limit) { const auto cut = [&](float v) { return std::fmin(limit, std::fmax(-limit, v)); };
    return std::fabs(std::hypot(cut(a.y), cut(1 + a.z)) - 1); }
// argv: Abstand der Tastendruecke in ms, Anzahl. Zaehlt die Schwuenge (Vorzeichenwechsel von plus nach minus).
int main(int n_, char** v) {
    if (n_ == 2) {   // Motorrad: Richtung -1 oder 1. Zeitpunkte in ms, ab denen das Spiel eine Hand erkennt (Fernbedienung: Spielwert = -x)
        const auto r = Wiimote::SwingWhileRiding(Vec3{static_cast<float>(std::atof(v[1])), 0, 0}); SwingQueue remote, left; int tr = 9999, tl = 9999;
        for (int ms = 1; ms < 400; ++ms) {
            const Vec3 a = remote.Update(ms == 1, r.remote, ms * 1000ull), b = left.Update(ms == 1 && r.nunchukX != 0, Vec3{r.nunchukX, 0, 0}, ms * 1000ull);
            if (-a.x > 1.3f && tr == 9999) tr = ms;
            if (-b.x > 1.3f && tl == 9999) tl = ms;
        }
        std::printf("%d %d", tr, tl); return 0;
    }
    if (n_ == 5) {   // Taste ms lang gehalten: Schwuenge des Nunchuks, Kraft vor und zurueck, Kraft auf und ab
        const int held = std::atoi(v[1]); Wiimote::HeldShake key; SwingQueue hand; int strokes = 0, last = 0; float y = 0, z = 0;
        for (int ms = 1; ms < held + 2000; ms += 5) {
            const Vec3 a = hand.Update(key.Update(ms <= held, ms * 1000ull), Vec3{0, 1, 1}, ms * 1000ull);
            y = std::fmax(y, std::fabs(a.y)); z = std::fmax(z, std::fabs(a.z));
            const int sign = a.z > 0.5f ? 1 : a.z < -0.5f ? -1 : 0; if (sign < 0 && last > 0) ++strokes; if (sign) last = sign;
        }
        std::printf("%d %f %f", strokes, y, z); return 0;
    }
    const int gap = std::atoi(v[1]), count = std::atoi(v[2]); SwingQueue swing; int strokes = 0, last = 0, n = 0; double sum = 0;
    for (int ms = 1; ms < gap * count + 2000; ms += 5) {
        const bool pressed = (ms - 1) % gap < 5 && (ms - 1) / gap < count;
        const Vec3 a = swing.Update(pressed, Vec3{0, 0, 1}, static_cast<uint64_t>(ms) * 1000); const float g = a.z;
        if (ms > 500 && ms < gap * count) { sum += Kraft(a, 3.4f) + Kraft(a, 2.1f); ++n; }   // wie das Spiel misst: Fernbedienung und Nunchuk
        const int sign = g > 0.5f ? 1 : g < -0.5f ? -1 : 0;
        if (sign < 0 && last > 0) ++strokes;
        if (sign != 0) last = sign;
    }
    if (v[3]) std::printf("%f", sum / n); else std::printf("%d", strokes);
}
"""
class Schwuenge(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ordner = tempfile.TemporaryDirectory(); p = cls.ordner.name; cls.exe = p + "/schwung"
        with open(p + "/t.cpp", "w") as f: f.write(QUELLE)
        subprocess.run(["clang++", "-std=c++20", "-O1", "-I", WURZEL + "/engine/wiicompiled/runtime/include", p + "/t.cpp", "-o", cls.exe], check=True)
    @classmethod
    def tearDownClass(cls): cls.ordner.cleanup()
    def zahl(self, abstand, anzahl): return int(subprocess.check_output([self.exe, str(abstand), str(anzahl)]))
    def test_einzelne(self): self.assertEqual(self.zahl(500, 3), 3)
    def test_schnell(self): self.assertEqual(self.zahl(200, 2), 2)       # der zweite Druck faellt in den ersten Schwung
    def test_haemmern(self): self.assertGreaterEqual(self.zahl(150, 20), 11)   # 3 s lang ohne Luecke, danach Schluss
    def test_hoert_auf(self): self.assertLessEqual(self.zahl(150, 20), 13)
    def test_kraft(self):   # Kraeftemessen: beide Haende zusammen ueber 3,25, mit etwas Luft
        self.assertGreater(float(subprocess.check_output([self.exe, "150", "30", "kraft"])), 3.8)
    def gehalten(self, ms): return [float(t) for t in subprocess.check_output([self.exe, str(ms), "salto", "x", "x"]).split()]
    def test_salto(self):   # kurzer Druck: genau ein Schwung, vor und zurueck UND auf und ab
        zahl, vor, auf = self.gehalten(100); self.assertEqual(zahl, 1); self.assertGreater(vor, 2.1); self.assertGreater(auf, 2.1)
    def test_halten(self): self.assertGreaterEqual(self.gehalten(2000)[0], 7)   # Duell: gehalten schuettelt es weiter
    def motorrad(self, x): return [int(t) for t in subprocess.check_output([self.exe, x]).split()]
    def test_motorrad_rechts(self):   # nur die Fernbedienung, sofort
        fern, nunchuk = self.motorrad("1"); self.assertLess(fern, 40); self.assertEqual(nunchuk, 9999)
    def test_motorrad_links(self):    # der Nunchuk, lange vor der Fernbedienung, die sonst nach rechts springen laesst
        fern, nunchuk = self.motorrad("-1"); self.assertLess(nunchuk, 40); self.assertGreater(fern, nunchuk + 80)
if __name__ == "__main__": unittest.main()
