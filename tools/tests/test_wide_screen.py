"""Was mit Anzeigen und Vollbildflaechen im breiten Bild passiert (wide_screen.h), mit Massen aus dem Spiel."""
import pathlib
import subprocess
import tempfile
import unittest

INCLUDE = pathlib.Path(__file__).resolve().parents[2] / "engine/wiicompiled/runtime/include"
TEST = r"""
#include "wide_screen.h"
#include <cmath>
#include <cstdio>
using namespace WideScreen;
int fehler = 0;
void Gleich(const char* was, float ist, float soll) {
    if (std::fabs(ist - soll) > 0.05f) { std::printf("%s: %g statt %g\n", was, ist, soll); ++fehler; }
}
float Nach(Axis a, float x) { return a.scale * x + a.shift; }
int main() {
    const float k = For(3440, 1440, 16 / 9.f).x;
    Gleich("21:9", k, 1.34375f);
    Gleich("16:9", For(1920, 1080, 16 / 9.f).x, 1);
    Gleich("16:10 hoch", For(1920, 1200, 16 / 9.f).y, 1.1111f);
    Gleich("16:10 breit", For(1920, 1200, 16 / 9.f).x, 1);
    Gleich("ohne Fenster", For(0, 0, 16 / 9.f).x, 1);
    const auto rand = [&](float x) { return 320 + (x - 320) / k; };
    const auto teil = [&](float a, float b, bool hoch = false, bool welt = false) { return ForPart(a, b, 640, k, hoch, welt); };
    Gleich("Anzeige", Nach(teil(30, 110), 30), rand(30));
    Gleich("Rauschen", Nach(teil(0, 640), 0), 0);
    Gleich("Flaeche schiebt sich herein", Nach(teil(66, 726), 66), 66);
    Gleich("Pfeilspitze wartet draussen", Nach(teil(658, 752), 658), 658);
    Gleich("Marke ueber einem Gegner", Nach(teil(658, 752, false, true), 658), rand(658));
    Gleich("Blende aussen", Nach(teil(-67.2f, 9.6f, true), -67.2f), -67.2f);
    Gleich("Blende innen", Nach(teil(-67.2f, 9.6f, true), 9.6f), rand(9.6f));
    Gleich("rechte Blende innen", Nach(teil(470.4f, 748.8f, true), 470.4f), rand(470.4f));
    Gleich("rechte Blende aussen", Nach(teil(470.4f, 748.8f, true), 748.8f), 748.8f);
    Gleich("Blende knapp draussen, innen", Nach(teil(-142.1f, -34.6f, true), -34.6f), rand(-34.6f));
    Gleich("Blende knapp draussen, aussen", Nach(teil(-142.1f, -34.6f, true), -142.1f), -142.1f);
    Gleich("hohe Flaeche weit draussen", Nach(teil(-500, -200, true), -200), -200);
    Gleich("im Originalformat", Nach(ForPart(30, 110, 640, 1, false, false), 30), 30);
    const auto seite = [&](uint32_t nr, float x, float y) { return Nach(ToSide(640, k, SideOf(nr, x, y).x, 1), x); };
    Gleich("Karte am linken Rand", seite(0x24, 41, 290), 41 / k);
    Gleich("Waffe am rechten Rand", seite(0x26, 614, 300), 640 - 26 / k);
    Gleich("Punkt auf der Karte", seite(0x04, 80, 290), 80 / k);
    Gleich("dieselbe Zeichnung anderswo", seite(0x04, 400, 100), rand(400));
    Gleich("unbekannte Anzeige", seite(0x09, 100, 100), rand(100));
    Gleich("Regler auf 0", Nach(ToSide(640, k, 1, 0), 614), rand(614));
    Gleich("bei 16:9", Nach(ToSide(640, 1, 1, 1), 614), 614);
    float m[16] = {2 / 640.f, 0, 0, -1, 0, -2 / 360.f, 0, 1};
    if (!IsFlatDrawing(m, true)) { std::puts("Menue nicht erkannt"); ++fehler; }
    Apply(m, Middle(k, 640), Middle(1, 360));
    Gleich("linker Rand", m[3], -1 / k);
    Gleich("rechter Rand", m[0] * 640 + m[3], 1 / k);
    Gleich("oben", m[7], 1);
    float voll[16] = {2 / 640.f, 0, 0, -1, 0, -2 / 448.f, 0, 1};
    if (IsFlatDrawing(voll, true)) { std::puts("Vollbildeffekt faelschlich erkannt"); ++fehler; }
    return fehler;
}
"""


class WideScreen(unittest.TestCase):
    def test_parts(self):
        with tempfile.TemporaryDirectory() as ordner:
            quelle = pathlib.Path(ordner) / "t.cpp"
            quelle.write_text(TEST)
            subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Werror", f"-I{INCLUDE}", quelle, "-o", f"{ordner}/t"], check=True)
            lauf = subprocess.run([f"{ordner}/t"], capture_output=True, text=True)
            self.assertEqual(lauf.returncode, 0, lauf.stdout)


if __name__ == "__main__":
    unittest.main()
