"""Jeder Text des Setup-Menüs hat eine deutsche Fassung mit denselben Platzhaltern."""
import re
import unittest
from pathlib import Path

RUNTIME = Path(__file__).resolve().parents[2] / "engine/wiicompiled/runtime"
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


def german():
    source = (RUNTIME / "src/menu_text.cpp").read_text()
    return dict(re.findall(r'\{"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)"\}', source))


class MenuTexts(unittest.TestCase):
    def test_every_text_is_translated(self):
        used = used_texts()
        self.assertGreater(len(used), 120)
        self.assertEqual(sorted(used - german().keys()), [])

    def test_same_placeholders(self):
        for english, text in german().items():
            self.assertEqual(re.findall(r"%\w+", english), re.findall(r"%\w+", text), english)


if __name__ == "__main__":
    unittest.main()
