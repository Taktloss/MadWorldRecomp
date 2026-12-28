"""Jeder Text des Setup-Menüs hat eine Fassung in allen Sprachen mit denselben Platzhaltern."""
import re
import unittest
from pathlib import Path

RUNTIME = Path(__file__).resolve().parents[2] / "engine/wiicompiled/runtime"
NAMES = {"English", "Deutsch", "Français", "Italiano", "Español"}
STRING = r'"(?:[^"\\]|\\.)*"'


def joined(source):
    return "".join(s[1:-1] for s in re.findall(STRING, source))


def used_texts():
    texts = set()
    for name in ("src/setup_menu.cpp", "src/settings_overlay.cpp"):
        source = (RUNTIME / name).read_text()
        texts |= {joined(m) for m in re.findall(rf"\bTr\(((?:\s*{STRING})+)\)", source)}
        for choices in re.findall(r"ChoiceCombo\(.*?\{(.*?)\}", source):
            texts |= {t[1:-1] for t in re.findall(STRING, choices)}
        pages = re.search(r"kSetupPages\{\{(.*?)\n\}\};", source, re.S)
        if pages:
            texts |= set(re.findall(r'^    \{"([^"]+)"', pages.group(1), re.M))
    actions = re.search(r"kActions = \{\{(.*?)\n\}\};", (RUNTIME / "include/control_logic.h").read_text(), re.S).group(1)
    texts |= set(re.findall(r'^    \{"[^"]+", "([^"]+)"', actions, re.M))
    return {t for t in texts if re.search("[A-Za-z]{2}", t)}


def translations():
    source = (RUNTIME / "src/menu_text.cpp").read_text()
    table = source[source.index("kTexts[] = {"):source.index("\n};\n")]
    return [[t[1:-1] for t in re.findall(STRING, row)] for row in re.findall(rf"Row\{{((?:{STRING}|[\s,])+)\}}", table)]


class MenuTexts(unittest.TestCase):
    def test_every_text_is_translated(self):
        used = used_texts() - NAMES
        self.assertGreater(len(used), 120)
        self.assertEqual(sorted(used - {row[0] for row in translations()}), [])

    def test_all_languages_with_the_same_placeholders(self):
        rows = translations()
        self.assertEqual(len(rows), len({row[0] for row in rows}))
        for row in rows:
            self.assertEqual(len(row), 5, row[0])
            for text in row:
                self.assertTrue(text.strip(), row[0])
                self.assertEqual(re.findall(r"%\w+", row[0]), re.findall(r"%\w+", text), row[0])
                # The menu's font has Latin-1 only, see LoadFonts.
                self.assertTrue(all(ord(c) <= 0xFF for c in text), text)


if __name__ == "__main__":
    unittest.main()
