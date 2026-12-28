# MadWorld Recomp

Native PC-Version von MadWorld (Wii, PAL `RZZP8P` Rev 0) per statischer Rekompilierung.
Auftrag: `MadWorld-Recomp-Prompt.md`. Stand: `STATUS.md`. Reihenfolge: `PLAN.md`.

## Regeln
- Nichts behaupten, was nicht geprüft ist. "Kompiliert" heißt nicht "läuft".
- Nie ins Repo: Disc, extrahierte Dateien, Texturen, Schlüssel, übersetzter Spielcode.
  `tools/check_repo.py` prüft das vor jedem Commit (`--install` richtet den Hook ein).
- Übersetzten Code nie von Hand ändern. Übersetzer, Konfiguration oder Hooks anpassen.
- Jeder Stub loggt sich und steht in `STUBS.md`.
- Nach drei erfolglosen Versuchen stoppen und Befunde aufschreiben.
- Code ohne klare Lizenz nicht kopieren. Fremdes in `THIRD_PARTY.md` eintragen.
- Der nächste Meilenstein beginnt erst nach Abnahme durch den Prüfer (`.claude/agents/pruefer.md`).
- Rechenlast begrenzen: Bauen und Testen auf höchstens 4 Kernen (`taskset -c 0-3 nice -n 15 …`), der Rechner wird nebenbei benutzt.

## Aufbau
- `engine/wiicompiled/`: übernommener Übersetzer (C#) und Laufzeit (C++20), mit eigenen Änderungen
- `projects/rzzp8p/recomp.yml`: Eingaben, Adressen und Modulbindung für die PAL-Disc
- Skill `wii-recomp` (Repo `Taktloss/claude-skills`, lokal `~/Projects/claude-skills`): Wii- und PowerPC-Wissen für alle Projekte. Neue allgemeine Befunde dort nachtragen, committen und hochladen
- `tools/`: eigene Werkzeuge
- `README.md`: Projektseite, ohne Bilder aus dem Spiel (Wunsch des Nutzers, `check_repo.py` lehnt sie ab)
- `patches/aurora/`: eigene Änderungen an Aurora; `tools/patch_aurora.sh` wendet sie vor jedem Bau an. `ref/` selbst kommt nie ins Repo
- Aurora wird aus `ref/aurora-wiicompiled` gebaut; `ref/aurora` ist nur zum Vergleich da und weicht ab
- `ref/`, `work/`: nur lokal (fremde Repos, Disc-Inhalt, Ausgaben)

## Befehle
```bash
cd engine/wiicompiled/translator && dotnet build Translator.sln -c Release
dotnet test tests/Translator.Tests/Translator.Tests.csproj -c Release --no-build
python3 tools/make_function_map.py work/dtk/symbols.txt work/disc/sys/main.dol projects/rzzp8p/keine_funktionen.txt work/rzzp8p/MAP.txt
dotnet engine/wiicompiled/translator/src/Translator.Cli/bin/Release/net8.0/Translator.Cli.dll \
  translate-recursive 0x800062F0 --project projects/rzzp8p/recomp.yml
python3 tools/compile_translated.py work/rzzp8p 10 work/disc/files/dll/Rel/enemyRSO.rso 0x81549860   # alles, etwa 3 Minuten
python3 tools/check_wide_paired.py work/disc/sys/main.dol work/rzzp8p/MAP.txt \
  work/disc/files/dll/Rel/enemyRSO.rso 0x81549860 work/rzzp8p/generated/functions
python3 -m unittest discover tools/tests             # Gegentests der Werkzeuge
python3 tools/cputest/run.py work/cputest            # CPU-Vergleich mit Dolphin und qemu, etwa 15 s
tools/configure_runtime.sh && ninja -C work/build-runtime -j12 mkw_runtime   # Laufzeit ohne Spielcode
tools/test_runtime.sh                                # Tests der Laufzeit bauen und laufen lassen, ohne Spielcode
python3 tools/match_sdk.py work/dtk/symbols.txt projects/rzzp8p/sdk_map.txt   # Ersatzfunktionen zuordnen
python3 tools/make_region_table.py                   # sdk_map, sdk_data, nicht_ersetzen -> guest_versions.inc
python3 tools/find_spin_loops.py work/disc/sys/main.dol   # Warteschleifen, die der Compiler entfernen könnte
python3 tools/refs.py <Adresse|Name>                 # Datenzugriffe und Aufrufe einer Funktion
tools/build_game.sh [Kerne|alle]                     # alles übersetzen und Programm nach work/build-game bauen, sonst 4 Kerne
tools/run_game.sh [Sekunden]                         # Programm starten, Protokoll in work/run/letzter_lauf.log
tools/run_game.sh foto 5 9                           # ohne Fenster, eigener Speicherstand, Bilder nach 5 und 9 s: work/run/bild_5.png …, Protokoll work/test/lauf.log
WIICOMPILED_INPUT_SCRIPT="36:A 42:SRIGHT/2" tools/run_game.sh foto 50   # Tasten nach Zeitplan (Sekunde:Taste/Dauer), Namen in virtual_input.cpp
VORSPULEN=190 tools/run_game.sh foto 195              # bis Spielsekunde 190 vierfach schnell (TEMPO=4); Bilder und Tastenplan zählen Spielsekunden, Laden dauert darin länger
WIICOMPILED_INPUT_SCRIPT="26:A 30:PLUS 36:A 42:A 46:A 56:A 61:A 66:ROOM=201" tools/run_game.sh foto 90   # direkt in ein Level (Nummern: F10 → Debug)
WIICOMPILED_INPUT_SCRIPT="… 128:ENDTUTORIAL"           # beendet das Tutorial in "Central Station" (auch F10 → Debug)
WIICOMPILED_TUTORIAL_LESSON=805A52FC                  # ENDTUTORIAL hält vor dieser Lektion an. Reihenfolge: 805A549C 545C 541C 53DC 539C 535C 52FC (Punkte) 52BC (Kiste)
WIICOMPILED_TEXT_TRACE=1                             # protokolliert die Nummer jedes neuen Textes im Raum (idpac_cXXX_us.dat)
WIICOMPILED_INPUT_SCRIPT="… 110:BOSS"                  # im Level: Punkte für den Boss setzen, aufs offene Boss-Tor warten, Jack davorstellen (auch F10 → Debug)
WIICOMPILED_INPUT_SCRIPT="4:A 24:SETUP=2 30:KEY=F10"   # Setup-Menü auf Seite 0 bis 7 öffnen (GRAFIK, BILDRATE, STEUERUNG, TON, SPIELHILFEN, MODS, SYSTEM, DEBUG), Tasten im Setup-Menü drücken; im Spiel selbst kommt KEY= nicht an (läuft gut 2 s hinter den Bildern her)
WIICOMPILED_INPUT_LIVE=<Datei>                        # Tasten aus einer Datei; "MOVE=x/y/z/Nr" darin setzt Jack im Level um (neue Nr = neuer Befehl)
SPIELSTAND=nand_boss1 tools/run_game.sh foto 60      # anderer Speicherstand als Vorlage (Ordner in work/run), sonst nand_grund
BREITE=1720 HOEHE=720 tools/run_game.sh foto 60       # andere Bildschirmgröße; [video] window_width/window_height und force_aspect = false dazu in der Config.toml des Testordners
TESTORDNER=work/test_a tools/run_game.sh foto 60     # eigener Ordner je Lauf (auch Bilder und Protokoll), damit mehrere nebeneinander gehen
python3 tools/make_shader_seed.py ZIEL.db QUELLE.db …   # Shader-Startliste aus Testläufen sammeln, Ziel: runtime/assets/pipeline/initial_pipeline_cache.db
WIICOMPILED_INPUT_SCRIPT="… 107:BIND=0 109:KEY=K"      # Taste umlegen wie im Menü: Aktion Nr. 0 (`kActions` in control_logic.h) bekommt die nächste Taste
WIICOMPILED_INPUT_SCRIPT="26:PAD=a 98:PAD=-righty/0.1"   # Gamepad, das es nur im Spiel gibt (SDL-Namen, Dauer)
WIICOMPILED_INPUT_TRACE=1                            # protokolliert, welche Tasten beim Spiel ankommen, und ob Menü oder Kampf
WIICOMPILED_CHEATS="life lives saw weak"              # Cheats der Seite SPIELHILFEN beim Start einschalten
WIICOMPILED_FRAME_TRACE=1                            # meldet jedes Bild über 50 ms und alle 10 s Mittel und schlechtestes Bild
WIICOMPILED_AUDIO_TRACE=1                            # meldet jede leere Ton-Warteschlange; Aufnahme auswerten: tools/check_audio.py
WIICOMPILED_DISPLAY_TRACE=1                          # welche Anzeige (Nummer in core_*.idd) wo gezeichnet wird
WIICOMPILED_VOICE_TRACE=1                            # eine Zeile je Stimme: Dauer und größte Lautstärke (L/R 0000 = stumm)
python3 tools/make_prompt_table.py                   # wo die Tastensymbole in den Texturen der vier Sprachen liegen -> prompt_sprites.inc
python3 tools/make_text_prompts.py                   # wo die Texte Wii-Tasten nennen (vier Sprachen) -> text_prompts.inc; meldet nicht erfasste Texte
python3 tools/make_hd_textures.py AUSGABE/texture_dumps ZIEL   # Texturen vergrößern; ausgeben mit texture_replacements und texture_dumps = true in [video]
WIICOMPILED_SKIP_STRAP=1 tools/run_game.sh foto 7       # ohne Wiimote-Hinweis (rund 20 s früher); foto zeigt ihn sonst, damit alte Tastenpläne passen
WIICOMPILED_START_MENU=1 tools/run_game.sh foto 7       # mit Startmenü; foto überspringt es sonst, weil es auf eine Eingabe wartet
tools/test_setup_menu.sh                             # Setup-Menü mit Pfeiltasten, Gamepad und Maus bedienen, ohne Spiel
tools/build_windows.sh                               # Windows-Programm unter Linux nach work/build-windows bauen (vorher build_game.sh)
tools/run_windows_test.sh 6 14 60                    # Windows-Fassung unter Wine, stumm und ohne Fenster: work/test_win/bild_*.png
tools/test_zwischenbilder.sh                         # Auroras Tests der Zwischenbilder
BILDSCHIRM=240 tools/run_game.sh foto 60             # Testbildschirm mit 240 Hz
tools/paket/linux.sh; tools/paket/windows.sh         # fertige Pakete nach work/paket, prüft selbst auf Spieldaten (Stand: letzter Commit)
tools/paket/test_fortsetzen.sh work/disc               # Einrichtung abbrechen und fortsetzen, etwa 4 min
gh workflow run windows.yml -f version=v0.1.3        # Paket auf echtem Windows prüfen (GitHub, ohne Spieldaten)
WIICOMPILED_MODS=<Ordner>                            # anderer Mod-Ordner, sonst mods/ neben der Config.toml
tools/build_and_photo.sh 5 9                         # bauen, starten, Bilder und gefiltertes Protokoll
tools/stack.sh [Sekunden]                            # Aufrufketten des laufenden Programms: work/run/stack.txt
python3 tools/guest_threads.py <mem1.bin>            # Spiel-Threads mit Aufrufketten aus einem Speicherabbild
```

## Ersatzfunktionen (natives)
- Angemeldet wird mit der Adresse von Mario Kart Wii PAL; `sdk_map.txt` übersetzt sie nach MadWorld
- Funktionen, die nur MadWorld hat: Schlüssel `F0xxxxxx` für MadWorlds `80xxxxxx`
- FPS-Anzeige und stehendes Bild beweisen nicht, dass das Spiel läuft: `tools/guest_threads.py` zeigt, ob es wartet
