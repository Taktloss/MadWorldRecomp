# MadWorld Recomp

Native PC-Version von **MadWorld** (Wii, 2009) per statischer Rekompilierung: Der PowerPC-Code der europäischen Disc
(`RZZP8P`, Rev 0) wird nach C++ übersetzt und läuft mit einer eigenen Laufzeit direkt auf dem PC, ohne Emulator.

> **In Arbeit.** Das Spiel startet und ist in Tests bis vor das letzte Gebiet gespielt, aber noch nicht zum normalen Spielen fertig.
> Dieses Repo enthält **keine Spieldaten**. Wer es bauen will, braucht die eigene Disc.

| | |
|---|---|
| ![Kampf gegen Little Eddie](docs/bilder/little_eddie.jpg) Little Eddie, der erste Boss | ![Gebietskarte](docs/bilder/karte.jpg) Gebietsauswahl auf der Karte |
| ![Samurai-Halle](docs/bilder/samurai_halle.jpg) Samurai-Halle im Bistro | ![Shogun auf dem Dach](docs/bilder/shogun.jpg) Der Shogun auf dem Dach |
| ![Schlusskampf gegen die Shamans](docs/bilder/shamans.jpg) Schluss mit den Shamans | ![Schlusskampf gegen Frank](docs/bilder/frank.jpg) Frank: Fernbedienung im Kreis drehen |
| ![Elise in der Kirche](docs/bilder/elise.jpg) Elise in der Kirche | ![WINNER-Tafel nach dem Champion](docs/bilder/champion.jpg) Champion besiegt, Platz 1 |
| ![Setup-Menü](docs/bilder/setup_menue.jpg) Setup-Menü (F10) | ![Ladebildschirm](docs/bilder/ladebildschirm.jpg) Shader werden vor dem Start gebaut |

*Alle Bilder stammen aus eigenen Testläufen der PC-Version unter Linux.*

## Stand

| Bereich | Stand |
|---|---|
| Start, Logo-Videos, Menü, Speichern und Laden | läuft |
| Alle 15 Level der fünf Gebiete, vom Highway bis zum Champion | in Tests bis zum Ende gespielt, **mit Testhilfen** |
| Schlussszenen und Abspann | laufen bis zurück zum Titelbild |
| Tempo | 30 Bilder pro Sekunde wie im Original, an einzelnen Stellen gemessen |
| Steuerung | virtuelle Wii-Fernbedienung; Gamepad und echte Wiimote noch ungeprüft |
| Ton | noch nicht geprüft |
| Windows und macOS | noch ungetestet |

Testhilfen heißt: Punkte gesetzt, Leben aufgefüllt, Bosse geschwächt oder Jack im Level versetzt. Mit vollem Boss-Leben, aber
aufgefülltem eigenen Leben, ist bisher unter anderem Yokozuna besiegt. Einzelheiten stehen in [STATUS.md](STATUS.md).

## Bauen und starten (Linux)

Eine fertige Einrichtung gibt es noch nicht. Nötig sind Clang, CMake, Ninja, das .NET-8-SDK, Python 3, die entpackte eigene Disc
in `work/disc` und der Aurora-Stand aus [THIRD_PARTY.md](THIRD_PARTY.md) in `ref/aurora-wiicompiled`.
Die Vorbereitung (Übersetzer bauen, Funktionsliste erzeugen) steht in [CLAUDE.md](CLAUDE.md). Danach:

```bash
tools/build_game.sh      # übersetzt das Spiel und baut es, nutzt 4 Kerne
tools/run_game.sh        # startet das Spiel
```

F10 öffnet das Setup-Menü (Grafik, Ton, Steuerung, Debug). Unter „Debug“ kann man zum Testen direkt in ein Level oder zum Boss springen.

## Wie es funktioniert

- **Übersetzer** (C#): wandelt die Funktionen aus `main.dol` und `enemyRSO.rso` in C++ um
- **Laufzeit** (C++20): ersetzt die Wii-Systemteile wie Threads, Speicher, Disc, Eingabe und Ton
- **Grafik**: Aurora mit Dawn, unter Linux über Vulkan

Grundlage ist [Wiicompiled](https://github.com/patchzyy/Wiicompiled) mit eigenen Änderungen.

## Rechtliches

Lizenz: GPL-3.0, siehe [LICENSE](LICENSE). Fremde Quellen stehen in [THIRD_PARTY.md](THIRD_PARTY.md).
MadWorld gehört SEGA und PlatinumGames. Dieses Projekt ist inoffiziell und steht in keiner Verbindung zu ihnen.
Disc, extrahierte Dateien und übersetzter Spielcode gehören nicht ins Repo und dürfen nicht weitergegeben werden.
