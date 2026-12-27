"""Tastennamen in den Texten: die erzeugte Tabelle ist in sich stimmig, und die Suchmuster treffen alle vier Sprachen."""
import collections, importlib.util, os, re, unittest
WURZEL = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
spec = importlib.util.spec_from_file_location("make_text_prompts", os.path.join(WURZEL, "tools/make_text_prompts.py"))
werkzeug = importlib.util.module_from_spec(spec)
spec.loader.exec_module(werkzeug)


class Texttasten(unittest.TestCase):
    def test_muster(self):
        for text, erwartet in (
                ("Hold the/B Button and swing/the Wii Remote", [("B Button", "B"), ("Wii Remote", "Remote")]),
                ("Go up on the/+Control Pad.", [("up on the/+Control Pad", "CrossUp")]),
                ("tes A and B/Finishes", [("A", "A"), ("B", "B")]),
                ("le/bouton A. la telecommande/Wii", [("bouton A", "A"), ("telecommande/Wii", "Remote")]),
                ("il pulsante/Z, finale A", [("pulsante/Z", "Z"), ("A", "A")]),
                ("el Boton C y mando de Wii", [("Boton C", "C"), ("mando de Wii", "Remote")]),
                ("A Button Boy? A big one", [("A Button", "A")]),
                ("bouton Avant, A tout a l'heure", [])):
            self.assertEqual([(text[a:b], s) for a, b, s in werkzeug.find(text)], erwartet, text)

    def test_druecken_statt_schwingen(self):   # die ganze Wendung wird ersetzt, der Zeilenumbruch bleibt
        for text, stelle, woerter in (
                ("to/swing the Nunchuk.", "swing the Nunchuk", "press the "), ("them, swing/the Nunchuk to", "swing/the Nunchuk", "press/the "),
                ("Balance/simplement le/Nunchuk.", "Balance/simplement le/Nunchuk", "Appuie/simplement sur "),
                ("tiens./balance le Nunchuk/", "balance le Nunchuk", "appuie sur "),
                ("solo far /oscillare il Nunchuk.", "far /oscillare il Nunchuk", "/premere "), ("fai/oscillare il Nunchuk", "fai/oscillare il Nunchuk", "premi "),
                ("que mover /rdpidamente el Nunchuk.", "mover /rdpidamente el Nunchuk", "pulsar/"), ("mueve el/Nunchuk para", "mueve el/Nunchuk", "pulsa "),
                ("//Nunchuk  Att.", "Nunchuk", "")):
            (a, b, symbol), = werkzeug.find(text)
            self.assertEqual((text[a:b], symbol, werkzeug.words(text[a:b])), (stelle, "Nunchuk", woerter))

    def test_tabelle(self):
        wendungen = 0
        zellen, stellen = collections.defaultdict(list), collections.defaultdict(list)
        with open(os.path.join(WURZEL, "engine/wiicompiled/runtime/include/text_prompts.inc"), encoding="utf-8") as datei:
            for zeile in datei:
                if m := re.match(r"TEXT_PROMPT_CELL\((\w+), (\w+), (\d+), (\d+)\)", zeile):
                    zellen[m[1]].append((m[2], int(m[3]), int(m[4])))
                elif m := re.match(r"TEXT_PROMPT\((\w+), (\d+), (\d+), (\w+), \w+, (\d+), (\d+)\)", zeile):
                    stellen[m[1]].append((int(m[2]), int(m[3]), (m[4], int(m[5]), int(m[6]))))
                elif m := re.match(r"TEXT_PHRASE\((\w+), (\d+), (\d+), (\w+), (\d+), (\d+), (.+)\)", zeile):
                    stellen[m[1]].append((int(m[2]), int(m[3]), (m[4], int(m[5]), int(m[6]))))
                    self.assertLessEqual(len(m[7].split(",")), 24)
                    wendungen += 1
        self.assertGreater(len(stellen), 200)
        self.assertEqual(wendungen, 8)   # Salto und Kopfstoß in vier Sprachen
        alle = {z for liste in zellen.values() for z in liste}
        for liste in zellen.values():
            for i, a in enumerate(liste):
                for b in liste[i + 1:]:
                    self.assertTrue(abs(a[1] - b[1]) >= werkzeug.CELL or abs(a[2] - b[2]) >= werkzeug.CELL)
        for liste in stellen.values():   # in Textreihenfolge, ohne Überlappung
            ende = 0
            for anfang, laenge, zelle in liste:
                self.assertGreaterEqual(anfang, ende)
                self.assertIn(zelle, alle)
                ende = anfang + laenge


if __name__ == "__main__":
    unittest.main()
