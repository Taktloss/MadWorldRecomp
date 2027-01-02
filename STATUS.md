# STATUS

**Meilenstein M1:** Vom unabhängigen Prüfer am 26.12.2026 im zweiten Anlauf abgenommen (Commit `f858a8c`).
**Meilenstein M2:** Vom unabhängigen Prüfer am 26.12.2026 angenommen, mit Nacharbeiten (unten unter "Offen").
**Meilenstein M4:** Vom unabhängigen Prüfer am 28.12.2026 mit Auflagen angenommen (Stand `5e76acb`). Auflagen:
- STATUS.md berichtigen: erledigt
- Fairer Durchgang des Nutzers von Start bis Little Eddie: offen. Scheitert er an einem Spielfehler, ist M4 wieder offen
- Vor der Abnahme von M5: kurzer Dolphin-Vergleich für Treffer oder Finisher (Treffer), Bahnhof und Boss: erledigt am 28.12.2026, siehe "M4 bisher"

**M5 bis M9:** Vom unabhängigen Prüfer am 28.12.2026 geprüft (Stand `b5e051c`, Pakete 0.1.2). Einen Spielfehler, der das Durchspielen verhindert, hat er nicht gefunden.
- **M5 abgelehnt**, weil Belege fehlen: kein Durchgang am Stück, die meisten Bosse nur geschwächt besiegt, Finisher und Quick-Time-Events je Typ mit Gamepad offen, echtes Windows offen
- **M6 mit Auflagen angenommen:** Seite "Spieldateien" und die Reiter Bildrate, Spielhilfen und System fehlten, F10 statt F1. Nachgerüstet, siehe unten, noch nicht vom Prüfer nachgeprüft
- **M7 mit Auflagen angenommen:** in der Auswahl fehlten 144 FPS, freier Wert und unbegrenzt, eigene Auflösung (nachgerüstet, siehe unten). Weiter ohne anisotrope Filterung, Bicubic und experimentelle Spiellogik, Gründe in DECISIONS.md
- **M8 abgelehnt:** zwei Mod-Fehler beim Start (behoben, siehe unten, noch nicht vom Prüfer nachgeprüft), Schrift und Anzeige im HD-Paket nicht getrennt behandelt (nachgerüstet, siehe unten)
- **M9 abgelehnt:** macOS fehlt (seit 28.12.2026 vom Nutzer gestrichen), echtes Windows ungeprüft (Paket ohne Spiel jetzt geprüft, siehe unten), abgebrochene Einrichtung kompiliert von vorn (behoben, siehe unten). Pakete, Anleitung und Fehlerfälle sind in Ordnung
- M6 und M7 zählen erst, wenn M5 abgenommen ist

**Meilenstein M3:** Vom unabhängigen Prüfer am 27.12.2026 abgenommen (Commit `b05ec82`), mit Nacharbeiten (unten unter "Nach der Abnahme von M3").

## Geprüft (selbst ausgeführt)
- `main.dol` und `enemyRSO.rso` übersetzt: 26.793 Funktionen (22.885 + 3.908), Abschluss ohne Fehler
- Vollständig gegen zwei Listen, die nicht aus der Übersetzung stammen: 22.835 Funktionen aus `MAP.txt` und 3.903 aus den
  Tabellen des RSO. Die 55 weiteren hat der Übersetzer selbst angelegt (Sprungziele und Scheinadressen wie `80120000`)
- Alle 26.793 Funktionen kompiliert (Clang, 536 Bündel, 0 Fehlschläge, 153 s), keine fehlenden oder doppelten Symbole
- Übersetzer-Tests: 1.439 von 1.439 bestanden. Gegentests der Werkzeuge (`tools/tests`): 54 von 54
- CPU-Vergleich, 199.322 Ergebnisse aus 1.329 Testprogrammen gegen Dolphins Interpreter: 186.970 bitgleich,
  12.352 durch benannte Regeln zugelassen, 0 Fehler. Gegen qemu (75.008): 73.133 bitgleich, 1.875 zugelassen, 0 Fehler
- Echte Doubles in Paired-Befehlen: 3 Leser im ganzen Spiel, alle in `80306C04`, alle mit voller Genauigkeit
  (`tools/check_wide_paired.py`; Funktionsargumente, Rückgaben und Stapelplätze verfolgt das Werkzeug nicht)
- RSO-Import `jkRigEvent__7cEm0480F…` bleibt offen und zeigt wie beim SDK-Lader auf `_unresolved`.
  Einzige Verwendung: Eintrag `+0x74` der Methodentabelle von `cEm0480`

### M2 bisher
- `tools/build_game.sh` baut das Programm mit allem übersetzten Code (4 Kerne, etwa 4 Minuten ganz neu)
- Beobachtet: OS-Init, 4 Spiel-Threads, Disc-Dateien, GX, VI, WPAD/KPAD, AI und AX starten. Ton wurde nicht angehört
- Bilder (`tools/run_game.sh foto`): (Zeiten vom 26.12., heute steht der Hinweis bis etwa 22 s) Sicherheitshinweis bis etwa 14 s, zwei Logo-Videos (17 bis 24 s),
  "A Nunchuk is required to play" (24 bis 26 s), danach TV-Rauschen mit "Communications … interrupted". Läuft 5 Minuten ohne Absturz
- `enemyRSO.rso` lädt und bindet das Spiel selbst. Adresse in 4 Starts gleich: Modul `0x81549860`, BSS `0x817E4860`.
  Die Laufzeit bricht ab, wenn es woanders liegt
- Spiel-Unterbrechungen werden beim Freigeben der Interrupts zugestellt (`os_interrupt.cpp`), sonst hängt die Pad-Abfrage
- MadWorld beendet Aufgaben mit einer C++-Ausnahme. Der Sprung in deren Fänger ist ersetzt (`os_thread.cpp`,
  `ExceptionTransferControl_MadWorld`). Über 200 weitere Funktionen haben Fänger (eigene Zählung 235, Prüfer 228); sie brechen mit Meldung ab
- Ersatzfunktionen der Laufzeit sind auf Adressen von Mario Kart Wii ausgelegt. `tools/match_sdk.py` ordnet sie zu:
  Ergebnis in `projects/rzzp8p/sdk_map.txt`, Gegenprobe 215 richtig, 1 falsch, 36 offen. Ob jede Ersatzfunktion zu MadWorlds
  SDK-Fassung passt, ist offen
- SDL ist hier nur mit PipeWire gebaut; die Entwicklerdateien für ALSA und PulseAudio fehlen auf diesem Rechner

### M4 bisher
- Gegner aus dem RSO, vom Prüfer am 28.12.2026 gemessen: In 12 s Kampf im Tutorial liefen 175 verschiedene Funktionen aus `enemyRSO.rso`.
  Der erste Gegner hat seine Methodentabelle im RSO, läuft auf Jack zu und verliert durch Schläge Leben
- Bildvergleich mit dem Original in Dolphin (28.12.2026, gleicher Spielstand, gleiche Tasten, beide 854x480, mit dem Auge und mit Differenzbild):
  Menüs, Karte, Eröffnungsszene von "Central Station" (14 Bildpaare im Abstand von 13 s) und der Tutorialbeginn mit Anzeige stimmen überein in Figuren, Schatten, Farben, Text und Lage.
  Unterschiede: Regen und Rauch (laufen zufällig), Wii-Tasten statt unserer Symbole und der schwarze Rand, den wir abschneiden (beides Absicht)
  - Kampf im Tutorial, nach Augenschein: Schläge, Treffer, Blut, "KRAASH", Schwung-Anzeige, der Gegner, der folgt, Karte und Kamera passen.
    A gilt nur kurz gedrückt als Schlag (0,12 s trifft, 0,3 s nicht, in beiden gleich). Offen: Finisher im Vergleich
  - Bahnhof und Little Eddie (28.12.2026, je ein Lauf, gleicher Spielstand, gleiche Schritte, nach Augenschein): Halle, Hinweis auf die Zeitgrenze, Reifen mit "LIFT", "Rocket Reamer" mit dem Baron
    und Untertiteln, Boss-Frage, Gong, Vorspann des Bosses, Kampfbeginn und Bossanzeige passen in Figuren, Schatten, Farben, Text und Lage. Der Boss steht bei Kampfbeginn auf 0,001 am selben Ort.
    Unterschiede: unser Vorspann ist etwa 4 s früher fertig (62,5 gegen 58,9 s, vermutlich Laden), unsere Tastensymbole und der abgeschnittene schwarze Rand (beides Absicht).
    Testhilfen auf beiden Seiten: Raumsprung, 1.600.000 Punkte, Jack vor das Tor gestellt, Leben aufgefüllt, Boss auf 30 Leben. Der Schlussangriff wurde nicht verglichen.
    Skripte und Bilder nur lokal: `work/m5/lauf.sh`, `work/m5/vergleich.py`, `work/m5/n1.jpg` bis `n3.jpg`
  - Offen: In der Einstellung "Who's there? Show yourself!" hat die Schattenkante rechts in Dolphin zwei kleine Zacken, bei uns ist sie gerade. Auch mit dreifacher Auflösung und
    genauer Tiefe in Dolphin gleich. Ursache nicht gefunden, mit einer echten Wii nicht verglichen
- "Central Station" am Stück vom Startbildschirm über die Karte bis zu Little Eddie gespielt (28.12.2026, Testprogramm, vierfaches Tempo, ohne Raumsprung und ohne Versetzen).
  Kein Absturz und kein Spielfehler gesehen:
  - Tutorial, 200.000 Punkte, Bonusrunde "Turbinator", Fußweg in den Bahnhof, Sprung an der Treppe auf den Steg, "Rocket Reamer", Gong, Bosskampf mit vollen 1500 Leben.
    Durch echte Treffer auf 1 Leben gebracht, der Schlussangriff begann, dann war die Testzeit um
  - Schlussangriff in einem eigenen kurzen Lauf geprüft (Sprung in den Bahnhof, Jack an den Gong gestellt, 1.600.000 Punkte gesetzt, Leben aufgefüllt, Boss auf 30 Leben gesetzt): Bewegungen, "WINNER", Ranking 178, zurück auf der Karte.
    Dass er im langen Lauf nicht fertig wurde, lag am Testprogramm: Es wollte weglaufen, statt zu schütteln
  - Testhilfen im langen Lauf: Leben und Versuche aufgefüllt, Punkte zweimal gesetzt (199.000 und 1.600.000), Testprogramm im Bahnhof einmal ausgetauscht (das Spiel lief weiter)
  - Berichtigt: Hier stand, das Tutorial sei zweimal ganz ohne Testhilfen geschafft worden. Das ist nicht belegt: In den erhaltenen langen Läufen war die Lebenshilfe
    eingeschaltet (im Tutorial vermutlich wirkungslos), andere Protokolle sind überschrieben. Der Prüfer spielte 1400 Spielsekunden ohne Hilfen, ohne Absturz, aber nicht bis zum Ende
  - Am Ende von `work/test_m4t2/lauf.log` steht ein Signal 11. Es kommt erst nach dem Verlust des Bildschirms beim Beenden des Tests, vermutlich kein Spielfehler
  - Fairer Durchgang ohne jede Hilfe: offen, den spielt der Nutzer selbst

### Windows, Zwischenbilder, Mods (28.12.2026)
- Menüteile nachgerüstet (28.12.2026), geprüft unter Linux mit Bildern jeder Seite in fünf Sprachen, Deutsch auch in 21:9:
  - Reiter GRAFIK, BILDRATE, STEUERUNG, TON, SPIELHILFEN (Cheats), MODS, SYSTEM (Sprache, Start), im Spiel dazu DEBUG. Sprache stand vorher unter GRAFIK, Cheats unter MODS
  - Startmenü: SPIELDATEIEN zeigt Fassung und Ordner, "Prüfen" vergleicht Namen und Größen mit der Dateiliste der Disc (`src/game_files.cpp`, 2028 Dateien, Inhalte nicht),
    "Öffnen" ruft den Dateiverwalter (geprüft mit einem Platzhalter für `xdg-open`, nicht mit echtem Dateiverwalter und nicht unter Windows). Seite und "Prüfen" auch im Windows-Programm unter Wine geprüft
  - Bildrate 90, 144, 165 und eigener Wert von 60 bis 360, im Bahnhof mit 144 gemessen (Anzeige 144, Spiellogik weiter 30). Eigene Auflösung 1,0x bis 8,0x (über 60 FPS bis 4x), 2,7x im Bahnhof angesehen
  - F1 wie F10, Select+Start wie beide Sticks (geprüft mit dem Gamepad aus dem Tastenplan). Offen: Minus+Plus an einer echten Wiimote
- Cheats (28.12.2026, `src/hle/cheats.cpp`, Seite MODS), geprüft unter Linux im Bahnhof mit Gegenlauf ohne Cheats: Leben 20 wird wieder 100, Tank 10 wieder 240, Versuche 0 wieder 2,
  Gegner stehen auf 1 Leben und fallen beim ersten Treffer (ohne Cheat 120 und 150), 100.000 Punkte je Druck, "Direkt zum Boss" setzt Punkte und wartet aufs Tor. Yokozuna behält 1600 Leben.
  Seite in fünf Sprachen und in 21:9 angesehen. Offen: andere Bosse mit "erster Treffer", Motorrad, Bonusrunden, Cheats im Windows-Programm
- Fehler aus dem Prüfbericht behoben (28.12.2026): ZIP mit alten DOS-Namen (Windows startete nicht) und Ordner namens `mod.json` (Linux startete nicht), beides mit `test_mod_files.py` und
  im Spiel unter Linux und Wine geprüft. Ohne eigenen Nachtest: `dvd_root="…"` ohne Leerzeichen im Startfenster, "MadWorld" statt "Mario Kart Wii" in Fehlermeldungen, Hinweis auf aktive Datei-Mods dort.
  In den Paketen ab 0.1.3
- Windows (`tools/build_windows.sh`, unter Linux gebaut): gesamter Spielcode übersetzt, Programm gebunden. Geprüft unter Wine: Logos, Shader-Bildschirm, Levelsprung nach Asian Town,
  Kampfbeginn mit Anzeige, 60 FPS, kein Absturz in 75 s. **Offen: echtes Windows**, Ton, Gamepad und Direct3D 12 dort
- Zwischenbilder (`patches/aurora/0007`, `vi.cpp`, Grafik → "Bilder pro Sekunde", Standard wie der Bildschirm). Geprüft in Asian Town: 60 FPS bei weiter 300 Spielbildern in 10 s,
  also gleiches Tempo. Neun Kampfbilder angesehen, ohne Bildfehler. Auroras Tests 22 von 22. Offen: 120 Hz und mehr am echten Bildschirm, VRR, übrige Level, Motorrad
- Mods (`mod_files.cpp` Ordner und ZIP, `mods.cpp` Anbindung, Menüseite MODS). Geprüft im Spiel: Texturmod als ZIP (248 rote Texturen), Dateimod (Logo-Video getauscht), beschädigtes ZIP
  gemeldet, Überschneidung angezeigt. Als Test mit bösartigen ZIPs: `tools/tests/test_mod_files.py`. Offen: Umschalten und Reihenfolge von Hand im laufenden Spiel, echte Riivolution-Pakete
- Einrichtung (`tools/paket/einrichtung`): 34 von 34 Fällen in `test_disc.py` richtig (alle Formate, beschädigt, falsche Disc, mit und ohne Schlüsseldatei). Die Pakete enthalten keine Wii-Schlüssel:
  RVZ, WIA, NKit und entpackte Ordner gehen so, ISO, WBFS, CISO und GCZ mit `keys.bin` oder `common-key.bin` neben der Disc oder dem Programm. Offen: NFS, NKit von MadWorld, eine echte `keys.bin`
- Pakete 0.1.1, geprüft am 28.12.2026: AppImage (107 MB) und Windows-ZIP (117 MB), je mit `pruefen.py` ohne Fund, auch keine Wii-Schlüssel. Erster Start aus der eigenen `.wbfs`:
  AppImage mit Schlüsseldatei neben dem Programm, fertig nach 705 s (4 Kerne, daneben lief ein Bau), danach Kampf in Asian Town; Windows-ZIP unter Wine mit Schlüsseldatei neben der Disc,
  fertig nach 340 s, danach das Menü. Offen: echtes Windows, Steam Deck, andere Linux-Systeme, Auswahl der Datei von Hand im Fenster
- Pakete 0.1.2, geprüft am 28.12.2026: `pruefen.py` auf den fertigen Dateien, erster Start des AppImage im üblichen Ordner und des Windows-ZIP unter Wine mit gemerktem Ordner (`WAHL=1 tools/paket/test_windows.sh`), beide bis ins Spielmenü
- Pakete 0.1.3, geprüft am 28.12.2026: `pruefen.py` ohne Fund. Linux: 0.1.2 eingerichtet, dann das AppImage 0.1.3 gestartet: baut einmal neu (144 s), Spielstand danach unverändert, Startmenü und Seite Spieldateien
  (2028 Dateien da). Windows-ZIP unter Wine: erster Start 247 s, danach das Startmenü. Beide Tests mit entpacktem Disc-Ordner. Nicht im Paket nachgespielt: Kampf, Cheats
- Vor dem Öffentlichmachen geprüft (28.12.2026): alle Dateistände im Verlauf und die Ausgaben 0.1.0 und 0.1.1 ohne Wii-Schlüssel, keine private Adresse, keine Pfade dieses Rechners
- Ordnerwahl beim ersten Start (28.12.2026), geprüft unter Linux mit dem ausgetauschten Startfenster im Paket 0.1.1: volle Einrichtung in einen anderen Ordner, Neustart von dort, verschobener Ordner wird wiederverwendet und das Spiel öffnet sein Menü, fehlender Ordner wartet und macht beim Auftauchen weiter, kein Schreibrecht, zu wenig Platz, noexec, `MADWORLD_ORDNER` ohne Frage. Seiten in fünf Sprachen angesehen, nicht jede Seite in jeder Sprache
- Offen: echte SD-Karte; steht `SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS` in der Umgebung, bricht Aurora beim Fensteröffnen ab (`window.cpp:705`), nur im Test aufgefallen
- Zwischenbilder bei 240 Hz (Testbildschirm, Asian Town, 720p): 234 bis 237 FPS ohne Nebenlast, weiter 300 Spielbilder in 10 s, Mitte 33,3 ms, 99 % unter 44 ms, einzelne bis 81 ms beim Laden.
  Sechs gleiche Augenblicke mit und ohne Zwischenbilder verglichen, keine Bildfehler
- Pakete 0.1.4, geprüft am 28.12.2026: `pruefen.py` ohne Fund. Linux: AppImage 0.1.4 über 0.1.3 gestartet, beim Bauen nach 30 von 92 Teilen beendet, der nächste Start machte weiter und war nach 57 s im Startmenü, Spielstände unverändert (16 Dateien).
  Windows-ZIP unter Wine: erster Start mit entpacktem Disc-Ordner 95 s, danach das Startmenü. Nicht im Paket nachgespielt: Kampf
- Abgebrochene Einrichtung macht weiter (28.12.2026, ab 0.1.4): umgewandelter Code und fertige Teile bleiben mit Prüfsumme liegen. Geprüft mit `tools/paket/test_fortsetzen.sh` unter Linux:
  zweimal beim Bauen abgebrochen, ein Teil beschädigt, danach fertig gebaut; kein fertiges Teil doppelt, Spielcode nicht noch einmal umgewandelt. Ein Abbruch beim Lesen der Disc oder Umwandeln beginnt von vorn
- Pakete 0.1.3 und 0.1.4 auf echtem Windows (28.12.2026, GitHub-Rechner mit Server 2022 und 2025, Ablauf `.github/workflows/windows.yml`, nur von Hand gestartet, ohne Spieldaten): Startfenster in fünf Sprachen,
  Grafikbibliothek lädt, Einrichtung meldet fehlende und falsche Disc, beiliegender Compiler baut den echten Vorkopf und ein eigenes Programm, das läuft. **Offen:** das Spiel selbst auf echtem Windows, Ton, Gamepad und echte Grafikkarte
- Pakete 0.1.5 auf echtem Windows (02.01.2027, GitHub-Rechner mit Server 2022 und 2025, Ablauf `.github/workflows/windows.yml`, nur von Hand gestartet, ohne Spieldaten): Startfenster in fünf Sprachen, Grafikbibliothek, Einrichtung und Compiler wie bei 0.1.3/0.1.4 bestanden.
  Der Ablauf prüft zusätzlich das RecompLauncher-Manifest gegen das Live-Schema (30 Einstellungen, 23 Aktionen, 4 Cheats), gleicht die Belegungen mit `control_logic.h` ab, prüft die neuen Cheat-Schalter und Mausrad-Belegungen in den Laufzeitobjekten,
  `RECOMPLAUNCHER_DATA`/`--data`, die Einrichtung ohne Fenster (`--prepare`, Fortschritt und falsche Disc) und die Weitergabe der Cheat-Schalter an ein Ersatzspiel. **Offen:** echte RecompLauncher-Oberfläche, das Spiel selbst auf echtem Windows,
  Verhalten von Cheats und neuer Eingabe im Spiel, Ton, Gamepad und echte Grafikkarte; eine echte Disc mit Schlüsseldatei war nicht dabei
- Windows-Programm unter Wine mit dem Stand nach 0.1.3 (28.12.2026, `tools/run_windows_test.sh`, mit Levelsprüngen und Cheats): Kampf in Level 103 mit simuliertem Gamepad (Vibration, Tastensymbole), Sprünge nach 106, 302, 401, 502, D01 und 201
  samt Boss-Sprung ohne Absturz (meist Einleitungen, nur kurz angesehen), Bildzeiten im Kampf im Mittel 33,3 ms je Spielbild. Ton über 119 s aufgezeichnet: eine Lücke von 0,3 ms im Vorspann, im Kampf keine
  - Abgebrochene Windows-Einrichtung (Abbruch bei 6 von 92 Teilen) macht weiter und wird fertig
  - **Direct3D 12 ungeprüft:** Wine lehnt es hier ab ("create fence handle failed", E_NOTIMPL), das Spiel wechselt dann von selbst auf Vulkan. Alle Windows-Bilder bisher sind also Vulkan; auf echtem Windows ist Direct3D 12 die erste Wahl

### Nach der Abnahme von M3
- Der Wiimote-Hinweis vor den Logos wird übersprungen (`strap_screen.cpp`, `[video] skip_strap_screen`, Vorgabe an; Schalter unter Grafik, "Start und Leistung"). Geprüft: Logos beginnen nach etwa 4 s
  statt 24 s, danach Titel und Speicherauswahl; Schalter umgelegt und in der `Config.toml` gespeichert. Aus: Die Schleife `8026F4F8` ist in C++ nachgebildet, weil ein Ersatz das Original aus dem
  Programm nimmt. Hinweis endet nach etwa 22 s wie vorher, A blendet ihn aus. Nicht geprüft: der Zweig für Progressive Scan
  - `tools/run_game.sh foto` zeigt den Hinweis weiter, damit die Zeiten der Tastenpläne stimmen (`WIICOMPILED_SKIP_STRAP=1` überspringt ihn)
- Behoben (Befund des Prüfers): Beide Sticks im selben Moment gedrückt öffneten das Setup-Menü und schlossen es sofort wieder. Geprüft mit dem Test-Gamepad, 0 ms Abstand: geht auf und beim nächsten Mal zu
- Offen (Befunde des Prüfers): Unser Ton war in seinen Dateiaufnahmen gegenüber Dolphin um etwa 0,5 % verschoben, das ist die Grenze der Tonregelung (`kMaxSteer`). Vermutlich liegt es am Takt der
  Dateiausgabe, am echten Tongerät nachmessen. Beschädigter Spielstand: kein Absturz, aber auch keine Warnung; was das Original tut, ist nicht verglichen

### M3 bisher
- Virtuelle Wii-Fernbedienung mit Nunchuk (`virtual_remote.cpp` Protokoll, `virtual_input.cpp` Eingaben): das Spiel erkennt sie.
  Geprüft nur mit Tastendrücken nach Zeitplan (`WIICOMPILED_INPUT_SCRIPT`). Tastatur mit echten Tastendrücken (XTest) vom Start bis zur Spielstandwahl geprüft, im Kampf noch nicht.
  Echtes Gamepad und echte Wiimote: offen. Vibration: siehe unten
- Damit erreicht: Titel, Spielstand-Auswahl, "New Game", Speichern und Laden (`save.dat`), Comic-Vorspann, Hauptmenü,
  Gebietsauswahl und das erste Level "Central Station" bis ins Tutorial. 225 s ohne Fehler im Aurora-Befehlsstrom, 48 bis 50 FPS.
  Jack läuft mit dem Stick (Tastenplan, Bilder); A löst Schläge aus, das Tutorial erkennt die Combo und verlangt danach
  den Aufwärtshaken per Schwung (Bilder, 26.12.2026)
- Behoben: Logo-Videos (SEGA, PlatinumGames) standen still. Das Spiel lädt eine Textur nicht neu, wenn am Platz schon dieselbe
  Adresse liegt (`8025686C`), und verlässt sich auf `GXInvalidateTexAll`. Aurora übersprang das bei Texturen, deren Objekt
  neu angelegt wurde. Korrektur: `patches/aurora/0001-…`, mit Test (vorher rot, danach 54 von 54 grün; mit eigenem kleinen
  Ersatz für GoogleTest ausgeführt, der nur lokal liegt). Danach Level-Lauf über 190 s, 48 bis 50 FPS
- Behoben: Untertitel der Zwischensequenzen zeigten falsche Zeichen. Der Ladebildschirm gab beim Abbau (`802353C8`) die Schrift frei,
  die gerade im gemeinsamen Platz stand, und das war schon die der Untertitel. Mit 8 MB/s Lesetempo tritt es auch ohne Korrektur nicht auf.
  Ersatz: `hle/loading_screen.cpp`, gibt nur die eigene Schrift frei
- Behoben: Jack versank im Boden. Eine Funktion gab ihr Gleitkomma-Ergebnis (`f1`) je nach Weg als gepacktes Paar oder als
  einfachen Wert zurück; Aufrufer über Zeiger können das nicht wissen. Die Animationskurve `8007E37C` lieferte so 0,01 statt 1,04
  als Hüfthöhe. Jetzt wandelt der Übersetzer `f1` vor jeder Rückkehr. 2 neue Tests (vorher rot); im Tutorial 27 s lang gemessen
- Behoben: Das Spiel lief 1,6-mal zu schnell (49 statt 30 Schritte pro Sekunde). Es wartet in `8026F2AC` in einer Leseschleife auf zwei
  Klingelzeichen eines 60-Hz-Weckers; Clang hat die Schleife entfernt, weil sie keine Nebenwirkung hat (im Maschinencode nachgesehen).
  Ersatz: `hle/frame_wait.cpp`. Danach gemessen: 30,0 Schritte pro Sekunde, Anzeige 30 FPS. Frühere Angaben von 48 bis 50 FPS sind damit überholt
- `tools/find_spin_loops.py` findet 58 solche Stellen. Sicher im Spielcode liegt nur `8026F2AC`, `804711FC` ist harmlos (liest Daten).
  Die übrigen liegen in SDK-Routinen; welche davon übersetzt laufen, ist nicht geprüft
- Wer A länger als 8 Spielschritte hält, greift statt zu schlagen (`802C5D98`). Bei zu hohem Tempo war das Fenster zu kurz
- Schwünge der Fernbedienung wirken (Tastenplan, Bilder, 26.12.2026): Das Tutorial nimmt Aufwärtshaken, Rückhand und die Kettensäge
  mit B senkrecht und waagerecht an, dazu den Rückwärtssalto per Nunchuk-Schwung. Danach Sprung mit Z, über den Schrotthaufen
  auf die Straße und der erste Kampf: Schläge, Lebensbalken, FINISH-Anzeige und Finisher mit A.
  Finisher mit B und A samt Schwüngen, Packen, Mitschleifen und Werfen nimmt das Tutorial an (Testprogramm `work/bot.py`, nur lokal);
  nächste Aufgabe dort: Reifen als Waffe. Längster Lauf: etwa 500 Spielsekunden im Level ohne Absturz. Echte Schwünge mit Gamepad oder Wiimote: offen
- Behoben: Nullzeiger-Zugriff beim Titelbild (Lesen von `0x45` in `8008F7D8`). Das Titelbild startet Effekt `0x45`, bevor die
  Effekttabelle (`80695520`) da ist; gemessen: Effektdaten nach 21,90 s, Zugriff bei 21,99 s, Laden fertig nach 22,10 s.
  Vermutet: Auf der Wii kommen die Daten später. Ersatz `hle/effect_table.cpp` meldet dann "nicht gefunden", der Effekt
  wird nicht angelegt. Nachlauf: 0 Nullzeiger-Meldungen, 4 Meldungen des Ersatzes, vier Level ohne Absturz
- Behoben: Übersetzerfehler bei Ersatzfunktionen. Hieß der CPU-Zustand in der Anmeldung anders als in der Funktion (`ctx`/`cpu`),
  hielt der Übersetzer sie für eine Funktion ohne Registerzugriff und übergab `r3`/`r4` nicht. Der erste Bau von `effect_table.cpp`
  stürzte deshalb ab. Betroffen waren nur unsere drei (`802353C8`, `8026F2AC`, `8008F7D8`). Neuer Test, vorher rot
- Levelsprung zum Testen (`hle/debug_rooms.cpp`): ruft den Raumwechsel des Spiels auf (`80200A10`, Raumnummer in `g_Game+0xC0`).
  Im Menü F10 → Debug mit echter Maus geprüft, in Testläufen `66:ROOM=201` im Tastenplan. Raumtabelle mit Namen: `805A3A98`
- Alle 20 Einzelspieler-Räume (103 bis 503) laden und zeigen Vorspann oder Spiel (Bilder, je etwa 30 Spielsekunden, 26.12.2026).
  In allen 20 lief das Testprogramm je etwa 100 Spielsekunden (kämpfen, fahren, Szenen), ohne Absturz und ohne neue
  Fehlermeldung. Im Weltraum-Boss (403) erkennt es den Gegner nicht: Jack wurde getroffen und starb, schlug aber nicht zurück.
  In 202 liegt der erste Kampf hinter dem Ausgang bei z = -20, über Brücke und Treppe
- Tod: "Jack died / Continue?" erscheint (106, 301, 403, 404, 406, 503); in 503 ging es danach zurück zur Karte.
  Weiterspielen mit "Yes" geprüft (106, 107): Leben wieder voll, Punkte bleiben, ein Versuch weniger (2, 1, 0); bei 0 zurück zur Karte
- Highway (106) mehrmals durchgespielt (340.000 bis 500.000 Punkte): das Spiel wechselt danach von selbst in den Bosskampf (107).
  Boss "Von Twirlenkiller" besiegt: Kettensägen-Duelle, Finisher und der Siegbildschirm "WINNER" erscheinen (Bilder, 26.12.2026).
  Highway und Boss am Stück mit vollem Bossleben (1400) geschafft: 300.000 Punkte, Zeit 15:04, danach Zwischensequenz mit Untertiteln
  und zurück zur Karte; keine Abstürze, keine Nullzeiger-Meldungen (26.12.2026). Einstieg per Levelsprung (`ROOM=106`), Lauf vierfach vorgespult.
  Hilfe dabei: Das Testprogramm füllt Jacks Leben und Versuche auf, Jack starb trotzdem 8-mal. Ohne diese Hilfe: offen.
  Speichern nach dem Sieg geprüft: Nach einem Neustart mit diesem Spielstand zeigt das Spiel Ranking 98 (vorher 256) und Spielzeit 00:18;
  300.000 stehen in `save.dat`. Auf der Karte ist trotzdem nur "Central Station" wählbar (alle vier Richtungen probiert).
  Vermutet: weil der Lauf per Levelsprung begann und "Central Station" nie beendet wurde. Nach dem Sieg über Little Eddie wird "Downtown" frei (siehe unten)
- "Central Station", Teile einzeln geprüft (Testhilfen: Tutorial per Debug beendet, Leben und Versuche aufgefüllt, Punkte gesetzt):
  - Kämpfen mit Punkten bis 184.800 ohne gesetzte Punkte; ab 200.000 startet die Bonusrunde "Turbinator" mit Ergebnistafel und Rückkehr ins Level
  - Jack läuft danach zu Fuß in den Bahnhof (Raum 0x103, Eingang bei z = -113)
  - Ab 1.600.000 meldet das Spiel den Bosskampf. Bonusrunde "Rocket Reamer" (vier Runden, Zug, "JACK DIED", Ergebnistafel) läuft.
    Dafür Sprung in Raum 0x103 und Jack in die Halle gesetzt; der Fußweg vom Eingang zur Halle ist offen
  - Boss-Schalter bei (0, 8, -13.5): Abfrage, Zwischensequenz und Kampf mit Little Eddie laufen (Leben 1500).
    Durch echte Treffer von 1500 auf 1030 gebracht; im Siegeslauf Leben auf 500 gesetzt (Testhilfe), von dort bis 1 erkämpft, dann Finisher,
    "WINNER", Ranking 178, zurück zur Karte (26.12.2026). Mit vollem Bossleben am Stück: offen
  - Freischaltung geprüft: Nach Neustart mit diesem Spielstand ist "Downtown" auf der Karte wählbar, das Level lädt und die Zwischensequenz läuft.
    Der Siegeslauf begann per `ROOM=103`, das ganze Level am Stück ohne Sprung: siehe "M4 bisher"
- "Downtown" (Raum 0x105), geprüft am 26.12.2026. Testhilfen: Sprung ins Level, Punkte auf 1.750.000 gesetzt, Leben aufgefüllt, Jack mit `MOVE` umgesetzt:
  - Normaler Start über die Karte mit Zwischensequenz; dort 76.500 Punkte ohne gesetzte Punkte erkämpft
  - Bonusrunden "Death Press" (startet in der Presse) und "Man Darts" (startet vor der Scheibe, Jack stand bei 45/-62) laufen mit Einführung, Zeit und
    Ergebnistafel. In der Presse einmal gewertet (10.000 Punkte); Treffer auf der Dartscheibe siehe "Bonusrunden zu zweit"
  - Erst nach beiden Runden schaltet das Spiel das Boss-Tor bei (28 / -32,8) ein, dann Abfrage, Gong und Kampf gegen Jude the Dude (Leben 1000)
  - Sieg: Leben auf 200 gesetzt (Testhilfe), von dort bis 1 erkämpft, dann Finisher, "WINNER", Ranking 124, zurück zur Karte.
    Mit vollem Bossleben und ohne Testhilfen am Stück: offen
  - "WINNER"-Tafel, geprüft (dritter Lauf, 15 Bilder und Zähler im Speicher): Sie startet bei 0 und zählt in 61 Schritten hoch.
    Body Count 0 → 16 (Speicher: 16), Versuche "x2" 0 → 200.000 (100.000 je Versuch), Punkte 2.028.000 → 2.228.000. Die Nullen im
    ersten Bild waren der Anfang der Zählung, kein Fehler. A überspringt sie
  - "DEATH PRESS" und "MAN DARTS" zeigen ohne Hochzählen die Rundenpunkte aus den Spieldaten (im Code gelesen: `fn_80242404`, derselbe Platz,
    in den die Runde schreibt). Im Lauf waren beide 0. Offen: Tafel nach einer Runde mit Punkten
  - Freischaltung geprüft: Nach Neustart mit diesem Spielstand startet "Red Line Highway" über die Karte, Jack fährt und wird angegriffen
- "Red Line Highway" vom Spielstand nach "Downtown" aus, geprüft am 26.12.2026 (Testhilfe: Leben aufgefüllt):
  - Über die Karte gestartet und bis zum Boss gespielt, 180.000 Punkte ohne gesetzte Punkte, Boss dort von 1400 auf 260 gebracht, dann war die Testzeit um
  - Sieg in einem zweiten Lauf mit Sprung (`ROOM=107`) und Bossleben 700: Duelle, Finisher, "WINNER", Ranking 98, Story-Szene mit Untertiteln
  - Freischaltung geprüft: Nach Neustart ist "Asian Town" mit "Great Wall St" (Boss Rinrin, 2.000.000 Punkte) wählbar, die Zwischensequenz läuft
- "Great Wall St" (Asian Town, Raum 0x201), geprüft am 27.12.2026 mit vielen Testhilfen (Sprung `ROOM=201`, Punkte gesetzt, Jack ans Boss-Tor
  umgesetzt, Leben aufgefüllt, Rinrins Leben von 1600 auf 2 gesetzt):
  - Level startet, Kämpfe geben Punkte (185.300 ohne gesetzte Punkte). Ab 2.000.000 Punkten geht das Boss-Tor (2,5 / -36,9) sofort auf
  - Rinrin: Kampf, Finisher, "WINNER", Ranking 94, zurück zur Karte. Mit vollem Bossleben nicht geschafft, offen. Bonusrunde "Money Shot": siehe "Bonusrunden zu zweit"
  - Freischaltung geprüft: Nach Neustart mit diesem Spielstand startet "Bistro La Lusty Geisha" (Boss Shogun, 2.250.000 Punkte) über die Karte
- "Bistro La Lusty Geisha" (Raum 0x202), geprüft am 27.12.2026 mit vielen Testhilfen (Sprung, Punkte gesetzt, Jack umgesetzt, Leben aufgefüllt,
  normale Gegner mit 1 Leben, Shogun auf 2 Leben gesetzt):
  - Boss-Tor (-4 / 22,7 / -120), Aufzug, Samurai-Halle; nach den Gegnern dort Kampf gegen den Shogun, Schlusskampf auf dem Dach, "WINNER", Ranking 71
  - Schwarze Umgebung am Boss-Tor geklärt, kein Fehler: Die Testhilfe hatte Jack aus dem fahrenden Aufzug zurückgesetzt
  - Bonusrunde "Hanabi" startet, einmal gewertet (Feuerwerk, 19.000 Punkte). Alles mit vollen Leben und ohne Testhilfen: offen
  - Freischaltung geprüft: Nach Neustart startet "Sumo Arena" (Boss Yokozuna, Ranking 53) über die Karte
- "Sumo Arena" (Raum 0x203, reiner Bosskampf gegen Yokozuna, kein Boss-Tor), geprüft am 27.12.2026 per Debug-Sprung:
  - Sieg gegen Yokozuna mit vollem Leben (1595 bis 0 nur durch Treffer, Schlusskampf, "WINNER", Spielzeit 14:10); Testhilfe: Jacks Leben aufgefüllt
  - Schneller Lauf mit Yokozuna auf 2 Leben: "WINNER", Ranking 53, gespeichert, danach Zwischensequenz (Raum 0xB08)
  - Freischaltung geprüft: Nach Neustart startet "Courtyard" (Mad Castle, Raum 0x301) über die Karte. Sieg ohne aufgefülltes Leben: offen
- "Courtyard" (Mad Castle, Raum 0x301), geprüft am 27.12.2026:
  - Normal gespielt (Jacks Leben aufgefüllt): Gegner, Wertung (0 bis 114.000 Punkte) und Zwischenszenen laufen
  - Boss "The Shamans" (weißer Werwolf mit Rudel) besiegt, Schlusskampf mit Motorrad, "WINNER", Ranking 49, gespeichert. Testhilfen: Punkte gesetzt,
    Jack ans Boss-Tor gesetzt, Jacks Leben aufgefüllt, Boss und Rudel geschwächt. Sieg gegen den ungeschwächten Boss: offen
  - Freischaltung geprüft: Nach Neustart startet die Szene vor "The Dungeon" (Boss Frank, 2.650.000 Punkte) über die Karte; Level selbst noch offen
- "The Dungeon" (Mad Castle, Raum 0x302), geprüft am 27.12.2026:
  - Normal gespielt (Jacks Leben aufgefüllt): Gegner und Wertung (0 bis 109.500 Punkte) laufen
  - Boss Frank besiegt: Schlusskampf mit gedrehter Fernbedienung, "WINNER", Ranking 36, gespeichert. Testhilfen: Punkte gesetzt, Jack ans Boss-Tor
    gesetzt, Jacks Leben aufgefüllt, Franks Leben mehrmals auf 2 gesetzt
  - Frank lädt sich im Kampf wieder auf (2 bis über 500 Leben); passt zum Spieltext "in a rechargeable package", also vermutlich gewollt
  - Mit vollem Leben nur angespielt (2500 bis 2170 in etwa 450 Spielsekunden), Sieg offen
  - Freischaltung geprüft: Nach Neustart starten Szene und Vorstellung von "Sanctuary" (Boss Elise, Ranking 18) über die Karte
- "Sanctuary" (Mad Castle, Raum 0x303, reiner Bosskampf gegen Elise), geprüft am 27.12.2026:
  - Jack läuft zu Fuß über die Brücke (Start z = 118) in die Kirche (Tür z = 31,6); dort beginnt Elises Auftritt
  - Elise besiegt: Schlusskampf, "WINNER", Ranking 18, gespeichert. Testhilfen: Elise auf 2 Leben gesetzt, Jacks Leben aufgefüllt
  - Mit vollem Leben nur angespielt (1000 bis 632 in etwa 1150 Spielsekunden, Jack dabei mehrmals gestorben), Sieg offen
  - Freischaltung geprüft: Nach Neustart startet die Szene vor "Access Hangar" (Area 66, Boss Kojack, 2.800.000 Punkte, Motorrad) über die Karte
- "Access Hangar" (Area 66, Raum 0x401, Motorrad), geprüft am 27.12.2026 (Sprung `ROOM=401`, Jacks Leben aufgefüllt):
  - Normal gefahren: 790.000 Punkte in etwa 220 Spielsekunden ohne gesetzte Punkte. Der Weg ohne gesetzte Punkte bis zum Boss ist offen (2.800.000 nötig)
  - Mit gesetzten Punkten (2.810.000) fährt Jack ohne Umsetzen weiter, das Spiel wechselt von selbst in den Bosskampf (Raum 0x404)
  - Kojack besiegt: Schlusskampf, "WINNER", Ranking 11, gespeichert. Testhilfe: Kojack von 2000 auf 2 Leben gesetzt; mit vollem Leben nicht versucht
  - Direktsprung `ROOM=404`: geht ebenfalls bis "WINNER" (siehe unten: "FINISH!" ohne Wirkung)
  - Bonusrunde "Road Rampage" (Raum 0x405) gespielt: 70.000 Punkte, danach weiter in Raum 0x406
  - Freischaltung geprüft: Nach Neustart startet "Facility" (Bosse "The Masters", 2.900.000 Punkte) über die Karte
- "Facility" (Area 66, Raum 0x402), geprüft am 27.12.2026 (Sprung `ROOM=402`, Jacks Leben aufgefüllt):
  - Normal gespielt: 56.000 Punkte in etwa 220 Spielsekunden. Der Weg ohne gesetzte Punkte bis zum Boss ist offen (2.900.000 nötig)
  - Mit gesetzten Punkten öffnet sich das Boss-Tor (0,0 / 9,1 / -5,6; Objekt `bl0531` statt `bl0533` wie in den Leveln davor)
  - "The Masters" besiegt: Auftritt, Kampf, "FINISH!", "WINNER", Ranking 5, gespeichert. Testhilfen: normale Gegner mit 1 Leben,
    Jack ans Tor umgesetzt, Bosse von 2000 auf 2 Leben gesetzt; mit vollem Leben nicht versucht
  - Bonusrunde "Money Shot II" wird freigeschaltet, im Level nicht gespielt; Fassung zu zweit startet (siehe "Bonusrunden zu zweit")
  - Freischaltung geprüft: Nach Neustart startet die Szene vor "Robot Factory" (Boss Martin) über die Karte
- "Robot Factory" (Area 66, Raum 0x403, reiner Bosskampf gegen Martin, einen großen Roboter), geprüft am 27.12.2026:
  - Martin (`em0650` in `enemyRSO.rso`, 2500 Leben) nimmt durch Schläge vom Podest in der Hallenmitte Schaden (Fläche 5 in `80694040`,
    2,6 m hoch), beobachtet je 150. Schläge vom Boden aus blieben in den Läufen ohne Wirkung
  - Martin besiegt: Schlussangriff, "WINNER", Ranking 2, gespeichert. Testhilfen: Martin auf 2 Leben gesetzt, Jack aufs Podest umgesetzt,
    Jacks Leben aufgefüllt. Mit vollem Leben in etwa 280 Spielsekunden nur 2500 auf 2200, Sieg offen
  - Freischaltung geprüft: Nach Neustart startet die Szene vor "The Strip" (Casino Land, Boss "Champion", 2.500.000 Punkte) über die Karte
- Bonusrunden zu zweit, geprüft am 27.12.2026 per Direktsprung (`ROOM=D01` bis `D0A`; gespielt hat nur Spieler 1. Testhilfen: Leben
  aufgefüllt, Jack zu Gegnern und Flaschen umgesetzt). Kein Fehler der Übersetzung gefunden, nichts am Programm geändert:
  - "Man Darts" (D01): Treffer auf der Scheibe werden gewertet, Lichter gehen an, Stand 29 zu 31 nach etwa 40 s. Dafür **B halten und seitlich
    schwingen**: Der Gegner fliegt etwa 7 m hoch. Schwung ohne B und A mit Schwung ließen ihn unten (höchstens 3,8 m)
  - Spielcode dazu: Die Scheibe (`8018A400`) wertet nur Gegner, die ihre Fläche in etwa 7,3 m Höhe berühren (Liste `+0x1AC0`), und rechnet
    Ring und Feld aus (`80065598`: Mitte 50, Ring darum 25, sonst Feldwert, doppelt oder dreifach)
  - "Death Press" (D04): zählt für beide Spieler, bis zum Ende durchgelaufen ("DRAW")
  - "Man Darts II" (D02): kurz gelaufen, 2 Punkte
  - "Money Shot" (D05): Flasche nehmen, zustechen (A halten, schwingen) und schütteln geht. **Kein Treffer auf eine Zielscheibe**, Punktestand blieb 0:
    Das Testprogramm zielt nicht genau genug, nach mehreren Anläufen abgebrochen. Ob Treffer zählen, ist offen
  - "Money Shot II" (D0A) und die Räume D06, D08, D09 starten und sind spielbar, nur kurz angesehen. D0A allein: Mittel 33,3 ms je Bild
  - Offen: dieselben Runden im Einzelspieler mit Punkten, Ergebnistafel nach einer Runde mit Punkten, D0B
- "FINISH!" ohne Wirkung: geklärt am 27.12.2026, Bedienfehler des Testprogramms, kein Fehler der Übersetzung gefunden. A muss **gehalten** werden:
  - Spielcode: `802C5198` und `802C4A50` starten den Schlussangriff (`802A47F0`, Zustand `0x44`) nur, wenn A noch gedrückt ist und
    der Zähler fürs Tippen (`+0x10F8`, etwa 8 Schritte) abgelaufen ist. Kürzeres Drücken ist immer ein Schlag
  - Messung gegen Martin: 31-mal 0,15 s getippt, kein Schlussangriff; das erste Halten über 0,5 s löste ihn aus, danach "WINNER"
  - Kojack per Direktsprung (`ROOM=404`): herangefahren (2,2 m), A 0,6 s gehalten, beim ersten Mal ausgelöst, "WINNER".
    Vorher hielt das Testprogramm A nur selten und maß den Abstand vermutlich zum eigenen Motorrad
  - Nicht mit einer echten Wii verglichen
- "The Strip" (Casino Land, Raum 0x501), geprüft am 27.12.2026: kein Boss. Ab 2.500.000 Punkten öffnet das Haupttor des Towers,
  hindurchgehen beendet das Level (Tabelle, Karte). Testhilfen: Punkte gesetzt, Jack vor das Tor gestellt, Leben aufgefüllt.
  "Man Darts II" lief von Einführung bis Ergebnis durch, mit 0 Punkten. Nach Neustart ist "The Tower" auf der Karte wählbar
- "The Tower" (Raum 0x502), geprüft am 27.12.2026: vier Stockwerke mit Kämpfen bis zum Ende, geht direkt ins Finale über.
  Testhilfen: Gegner geschwächt, Leben aufgefüllt; Punkte nicht gesetzt (792.650)
- Finale "Sky Stadium" (Raum 0x503, Champion Black Baron, `em0623`), geprüft am 27.12.2026 per Direktsprung:
  - Champion besiegt: Schüttel-Duell, "FINISH!", Schlussszene an der Dartscheibe, "WINNER", Ranking 1.
    Testhilfen: Baron auf 2 Leben gesetzt, Jacks Leben aufgefüllt. Das Duell selbst wurde ohne Eingriff gewonnen
  - Regeln des Duells aus dem Spielcode (`8029D310`): Auftakt mit beiden Händen (Leiste `+0x1248`), vier Einzelschläge mit je eigenem Schwung,
    einer mit beiden Händen (zählt erst ab Bild 55), nochmal schütteln, letzter Schwung. Danach A halten
  - Gefundener Fehler bei uns, behoben: Die virtuelle Fernbedienung schüttelte zu schwach (zusammen etwa 2,5, nötig über 3,25), der Auftakt
    war damit nicht zu gewinnen. Gemessen wird die Kraft, nicht das Tempo, und jede Achse ist gekappt (3,4 g und 2,1 g). Schwünge ohne Pause sind jetzt
    doppelt so stark und gehen im Bogen, der Nunchuk schüttelt auf und ab statt vor und zurück (`virtual_swing.h`, 5 Tests).
    Frühere Bosse sind damit nicht noch einmal gespielt; mit Tastatur, Gamepad oder echter Wiimote von Hand nicht geprüft
  - Offen: Wird der betäubte Baron (Leben 1) angegriffen statt A zu halten, stand sein Leben danach auf 1689, er blieb betäubt und
    der Kampf ging bis zum Ende des Laufs nicht weiter. Einmal beobachtet; ob das im Original auch so ist, ist nicht geklärt
  - Nach dem Schlussangriff wartet die Szene an der Dartscheibe auf einen Schwung von rechts nach links; danach "WINNER" und Schlussszenen
- Ende am Stück, geprüft am 27.12.2026 (Direktsprung ins Finale, danach ohne Sprung): Champion, Dartscheibe, "WINNER", Schlussszenen, letzter Schwung
  nach oben, Abspann (Raum 0xE03: Motorradfahrt, danach Namen auf Schwarz, zusammen etwa 430 Spielsekunden), Logos, Titelbild. Kein Absturz
  - Ranking 1 steht im Speicherstand. START auf diesem Spielstand bietet ein neues Spiel mit NORMAL oder HARD an; mit NORMAL beginnt die Einleitung
  - Offen: HARD starten; ob die Auswahl erst nach dem Durchspielen erscheint; neue Waffen, die der Abspann ankündigt;
    normales Tempo im Abspann (im Vorspulen zeigte die FPS-Anzeige 20 bis 31)
- Behoben: Schläge, Schreie und fast alle anderen Effekte waren stumm (27.12.2026, vom Nutzer gemeldet). Ein neues Geräusch liegt bis zu 3 ms in
  einer Warteschlange. Fragt das Spiel in dieser Zeit nach der Lautstärke, antwortet die Tonbibliothek 0, und `802668E8` schreibt diese 0 zurück.
  Ersatz: `hle/audio/sound_volume.cpp` (`804F969C`) nennt die bestellte Lautstärke. Schlagtest im ersten Level: vorher 92 von 93 Stimmen stumm,
  jetzt 2 von 110. Die eigentliche Ursache war der nächste Punkt; der Ersatz greift seitdem fast nie (1 Mal in 4 Läufen) und bleibt als Absicherung
- Behoben: Zerteilte Gegner wurden ungeschnitten weitergezeichnet (27.12.2026, vom Nutzer als "langgezogene Figur" am Boden in Raum 0x105 gemeldet).
  - Das Spiel zerteilt Figuren (`cSeveredBodyObj`, Schneider ab `800A57A0`), indem es Dreiecken über dem Schnitt in der Zeichenliste einen Farbindex mit
    durchsichtiger Farbe gibt. Der Schnitt am Knochen (`800A63D8`) ruft danach kein `DCFlushRange`. Der Listenspeicher der Laufzeit prüfte den Inhalt aber nur nach einem Flush neu.
  - Gemessen: vorher bis zu 1408 Zeichenaufrufe derselben veralteten Körperliste in einem Lauf. Jetzt vergleicht `CallDisplayList` jede Liste mit ihrem Inhalt,
    Kosten grob 1 % eines Kerns (hochgerechnet aus drei Läufen gleichzeitig bei vierfachem Tempo).
  - Vermutet, nicht im Bild bestätigt: dass genau das der Zacken auf dem Foto des Nutzers war. Lange Dreiecke fanden sich im Speicher nur an zerteilten Gegnern;
    die Szene selbst ließ sich nicht nachstellen, und der Farbindex dieser Dreiecke ist nicht einzeln geprüft.
- Behoben: Der Rückwärtssalto mit LB ging nicht (27.12.2026, vom Nutzer gemeldet; sein Protokoll: 12 Drücke kamen an, kein Salto).
  - Ursache: Der Salto will den Nunchuk vor und zurück (y), seit `ab12756` bewegte er sich nur auf und ab (z), wie es die Duelle brauchen. Jetzt macht
    ein Schwung beides. Dazu `HeldShake`: Ein kurzer Druck ist genau ein Schwung (vorher zwei), Halten schüttelt weiter. 2 neue Tests
  - Geprüft mit Skript-Gamepad im Tutorial ohne Zeitraffer: 5 Drücke, 5 Saltos; dazu im Laufen, mit LT und gehalten. Vorher in demselben Ablauf 0 von 5
  - Gegenprobe: ein Duell in Raum 107 gewonnen, im zweiten Lauf kam es zu keinem Duell. Nicht nachgeprüft: Black Baron (Testlauf kam nicht in den Kampf; der
    Nunchuk schüttelt jetzt rechnerisch stärker als vorher), Motorrad
  - Mit dem echten 8BitDo bestätigt: Lauf des Nutzers im Tutorial, 6 Drücke, 6 Saltos (Tastenprotokoll und Jacks Ort)
  - Falle: Ein Testschalter für die Richtung hatte y immer mitgeschickt und deshalb "nicht nachstellbar" vorgetäuscht. Vergleiche immer auch mit dem unveränderten Programm
- Texte: Wo das Spiel "den Nunchuk schwingen" verlangt (Salto, Kopfstoß), steht mit Gamepad oder Tastatur jetzt "press the" und das Symbol, in vier Sprachen
  (`TEXT_PHRASE` in `text_prompts.inc`, nur eigene Wörter). Im Spiel gesehen: Salto auf Englisch; die übrigen nur mit der Schrift des Spiels gezeichnet
- Behoben: Auf dem Motorrad ging das Seitenmanöver nur nach rechts (27.12.2026, vom Nutzer gemeldet).
  - Ursache: Das Spiel verteilt die Seiten auf die Hände (`801A69EC`, `801A6A20`): Ruck der Fernbedienung quer über 1,3 g = Zustand 3 (rechts),
    Ruck des Nunchuks quer = Zustand 4 (links). Zustand an der Maschine `+0x48c`. Unsere Eingabe bewegte den Nunchuk nur auf und ab
  - Jetzt ruckt bei "Schwung links" auf dem Motorrad der Nunchuk (`SwingWhileRiding`, `DebugRooms::OnBike`), zu Fuß bleibt alles wie vorher
  - Geprüft in Raum 0x106: 8 von 8 Schwüngen per Tastenplan und 4 von 4 mit dem rechten Stick des Skript-Gamepads auf der richtigen Seite;
    zu Fuß (Raum 0x201) bleibt der Nunchuk quer bei 0. Offen: echtes Gamepad, Maus, Access Hangar, Treffer an Gegnern links
- Behoben: Geräusche klangen beim Sterben der Gegner wie in einer Schleife, alles war zu laut und durcheinander (27.12.2026, vom Nutzer gemeldet).
  Der Ton-Thread des Spiels (`804F86CC`) holt je Aufwachen höchstens 4 Takte zu 3 ms nach. Unser Ersatz für das Warten aufs nächste Bild
  (`frame_wait.cpp`) stellte die Takte zu, ließ den Thread aber nicht laufen. So gingen knapp zwei Drittel der Takte verloren, Ausblenden und Stoppen
  dauerten 2,7-mal so lang, und der Nachklang wiederholte sich hörbar. Jetzt wechselt die Schleife nach jedem Takt den Thread (`OS_HLE_RunPendingReschedule`)
  - Verglichen mit dem Original in Dolphin, dieselbe Szene: Nachklang 2,31 s, vorher 6,33 s, jetzt 2,31 s; alle 12 Stimmen der Szene auf etwa 0,01 s
    gleich lang, Ausblendkurven und Gesamtpegel gleich. Taktverlust in zwei Levels: praktisch 0. Nicht verglichen: Todesschreie selbst, nicht angehört
- Töne für den Lautsprecher der Wiimote (27.12.2026):
  - Ohne echte Wiimote mischt `ax_mix.cpp` sie in den normalen Ton, bevor das Spiel sie auf 6 kHz und 4 Bit verkleinert. Regler "Wiimote-Lautsprecher"
    auf der Tonseite, Vorgabe 50 %. Vorher liefen sie mit halbem Tempo und voller Lautstärke. Geprüft nur mit erzwungenen Stimmen im ersten Level;
    welche Szenen den Lautsprecher benutzen, ist offen
  - Mit echter Wiimote gehen die Pakete jetzt an sie, gleichmäßig verteilt (`wiimote_host.cpp`). Ungeprüft: braucht die Wiimote des Nutzers
- Behoben: Absturz, wenn man im Vorspann ein Level auswählt. Der Sprung wartet jetzt, bis der Start fertig ist (`debug_rooms.cpp`, `StartedUp`).
  Geprüft mit drei Sprüngen (Titelbild, sofort nach dem Start, aus dem Menü)
- Behoben: Testläufe griffen nach dem echten Gamepad des Nutzers (Vibration, fremde Eingaben im Vorspann). `run_game.sh foto` lässt nur das gedachte zu
- Behoben: schwarze Balken oben und unten, gestauchtes Bild. Das Spiel zeichnet alles in die Zeilen 16 bis 464 und gibt 528 PAL-Zeilen aus; auf dem
  Fernseher war das also auch so. Ausgegeben werden jetzt nur die 448 Zeilen (`gx_copy.cpp`), das ist 16:9. Geprüft: Sicherheitshinweis, Logo,
  Titel, Spielstandwahl, Level; dazu 3440x1440 in exklusivem Vollbild ohne echten Bildschirm (Höhe ganz gefüllt). Am Monitor des Nutzers offen
- Setup-Menü (F10) im Vollbild statt der schmalen Leiste, erster Entwurf, geprüft am 27.12.2026: Seiten GRAPHICS, SOUND, CONTROLS, DEBUG, dazu RESUME und
  QUIT GAME. Das Logo kommt beim Öffnen aus `opening.bnr` der eigenen Disc; ist die Datei unlesbar, steht der Name als Text da
  - Mit echten Tastenereignissen geprüft: F10 auf und zu, Pfeile, Leertaste setzt ein Häkchen, Escape schließt. Fenster 854x480 und 1280x720
  - Nicht geprüft: Tasten umbelegen im neuen Menü, Vollbild
- Setup-Menü mit Gamepad, Maus und Pause, deutsch oder englisch, geprüft am 27.12.2026 (Level "Central Station" und PlatinumGames-Logovideo):
  - Gamepad: beide Sticks drücken öffnet und schließt, LB/RB blättert, A ändert, B geht zurück und schließt in der Liste. Die Zeile unten nennt
    die Tasten des zuletzt benutzten Geräts. Geprüft mit einem Gamepad, das es nur im Spiel gibt, nicht mit einem echten
  - Maus: echte Klicks (XTest) auf Einträge geprüft; Mausrad und "Zeigen allein blättert nicht" nur im Menütest ohne Spiel
  - Pause (`VI_HLE_PauseWhileMenuOpen`, `game_clock.h`): Spiel, Ton, Wecker und Spieluhr stehen, solange das Menü offen ist, das letzte Spielbild
    bleibt dahinter stehen (`patches/aurora/0005-…`). Zwei Bilder während der Pause sind bis auf den Bildpunkt gleich, der Ton verstummt je Pause
    genau einmal, das Video ging nach 15 s Pause an derselben Stelle weiter, kein Bild über 50 ms danach
  - In Ladepausen ohne neues Bild greift die Pause erst mit dem nächsten Spielbild. Länger als 15 s nicht geprüft
  - Wird der linke Stick beim Öffnen merklich vor dem rechten gedrückt, schüttelt Jack kurz (Belegung "Beide Hände schütteln")
  - Sprachen, geprüft am 28.12.2026: Menü in Deutsch, Englisch, Französisch, Italienisch, Spanisch. "Sprache des Spiels" (`[menu] game_language`: `auto` = wie das Menü,
    `en`, `fr`, `it`, `es`, wirkt ab dem nächsten Start) beantwortet die Frage des Spiels nach der Wii-Sprache (`SCGetLanguage_MadWorld` in `sc.cpp`). Vorher war es immer Englisch.
    Im Bild gesehen: Spielstände, VS-Bild und die drei Einstellungsseiten in Deutsch, Französisch, Italienisch und Spanisch, Startmenü Französisch und Spanisch, Tutorialtexte Französisch und Italienisch.
    Das Spiel öffnet dann auch die Kommentatoren der Sprache (`announce/fre`, `announce/ita`, gemessen; nicht angehört, Spanisch nicht gemessen). Deutsch hat die Disc nur beim Wiimote-Hinweis,
    sonst ist das Spiel dann Englisch. Offen: Übersetzungen von Muttersprachlern gegenlesen lassen, übrige Level in anderen Sprachen, HOME-Menü, Umschalten von Hand im Menü
  - Texte: `menu_text.cpp`, "Language / Sprache / Langue" unter GRAFIK (`[menu] language`: `auto`, `en`, `de`, `fr`, `it`, `es`), sofort wirksam. `auto` folgt dem System.
    `tools/tests/test_menu_texts.py` prüft, dass jeder Text eine deutsche Fassung hat. Seite DEBUG: Raumnamen und Messwerte bleiben englisch
- Shader vor dem Spielstart, geprüft am 27.12.2026: Ladebildschirm mit Logo und Balken, erst danach startet das Spiel. Enter, Escape oder eine
  Gamepad-Taste überspringt (mit Enter geprüft), Schalter "Build shaders before the game starts" unter GRAPHICS (`precompile_shaders`, sonst an)
  - Die Startliste kommt jetzt aus eigenen Läufen durch alle 15 Level: 1735 Einträge statt der 1101 von Mario Kart Wii (`tools/make_shader_seed.py`).
    Sie enthält nur Grafikzustände. Shader, die in den Läufen nie vorkamen, werden weiter beim Spielen gebaut
  - Gemessen: 3,3 bis 8,8 s mit leeren Speichern (auch Mesa), je nach Last des Rechners, 1,2 s beim zweiten Start
  - Nicht geprüft: ob dadurch Ruckler im Level messbar weniger werden. Testläufe mit `foto` warten nicht (`WIICOMPILED_PRECOMPILE=1` schaltet es ein)
- Setup-Menü, behoben am 27.12.2026: "Rechts" kam nur in die Seite, wenn zufällig ein Schalter auf gleicher Höhe lag. Jetzt geht es immer hinein,
  "Links" zurück (`tools/test_setup_menu.sh`, im Spiel mit Tastatur und nachgebildetem Gamepad geprüft; echtes Gamepad nicht)
- Startmenü vor dem Spiel (schlichte Fassung für M3) und neuer Look aller Menüs, geprüft am 27.12.2026: SPIELEN, EINSTELLUNGEN, BEENDEN
  (`setup_menu::DrawStartMenu`, `settings_overlay::ShowStartMenu`). Schalter "Startmenü zeigen" (`[video] start_menu`, sonst an)
  - Im Programm mit echten Tasten (854x480; Startmenü und Einstellungen auch 3440x1440): Einstellungen öffnen, Seite wechseln, F10 zurück, Spielen, Spiel läuft bis zum Sicherheitshinweis.
    Pfeiltasten, Gamepad und Maus erreichen alle drei Einträge (`tools/test_setup_menu.sh`, ohne Spiel). BEENDEN nur dort, echtes Gamepad nicht
  - Behoben (vom Nutzer gemeldet): ZURÜCK öffnete die Einstellungen sofort wieder, nur Esc und F10 gingen. Mit Enter und Maus im Programm
    geprüft, ebenso SPIELEN mit der Maus. B am Gamepad geht denselben Weg, im Programm nicht geprüft
  - Behoben (vom Nutzer gemeldet): Maus und Tastencursor markierten zwei Einträge zugleich. Jetzt zählt nur das zuletzt benutzte Gerät, in beiden
    Menüs (Menütest, dazu Bilder aus dem Programm mit Maus und Pfeiltasten)
  - Solange das Menü offen ist, entstehen die Shader schon im Hintergrund; bleibt danach etwas übrig, folgt der Ladebildschirm wie bisher
  - Die Seite DEBUG fehlt in den Einstellungen vor dem Spiel, weil sie ein laufendes Spiel braucht
  - Bedienelemente der Seiten sind jetzt eigene (`setup_menu::Toggle`, `Slider`, `BeginChoice`, `Button`, `Section`): Name links, Regler rechts
  - Behoben: X am Gamepad und danach eine Taste der Tastatur ließ ImGui auf einen ungültigen Zustand laufen (im Menütest ein Abbruch)
  - Offen für M6: Disc auswählen und prüfen, Spieldateien, Mods
- Bildfilter zwischen fertigem Spielbild und Fenster (`runtime/src/present_filter.cpp`, Anschluss in `patches/aurora/0002-…`), geprüft am 27.12.2026
  im ersten Level bei 1280×720 mit Bildvergleich. Schalter unter GRAPHICS, sofort wirksam: `smaa`, `fsr1`, `sharpness` (alle sonst aus)
  - Beim Verkleinern (Auflösung höher als das Fenster) zählt jetzt immer jeder Bildpunkt mit, vorher nur vier
  - Zeit der Grafikkarte je Spielbild (RX 9070 XT, `drm-engine-gfx`, je ein Lauf): 1x 0,47 ms, 1x mit SMAA, FSR 1 und Schärfen 0,57 ms,
    4x mit SMAA 3,42 ms. Am glattesten sah 4x mit SMAA aus
  - Wieder ausgebaut, weil ohne Nutzen: FXAA (matschig, kaum billiger als SMAA), anisotrope Filterung 16x (in dieser Szene kein sichtbarer
    Unterschied), MSAA (Absturz: Aurora kann die Tiefe nicht aus einem MSAA-Bild kopieren, das Spiel tut das aber)
  - FSR 1 ist nicht gegen AMDs Original verglichen, nur nach Augenschein. Nicht geprüft: andere Level, Fenster größer als 720p, Zwischenbilder dazu
  - TAA und FSR 2.2, nur am Code beurteilt, nicht ausprobiert: Die Zwischenbilder kennen alte und neue Lage vieler Objekte, daraus ließen sich
    Bewegungsdaten machen. Dafür bräuchte jeder Spiel-Shader einen zweiten Ausgang. Regen, Partikel und HUD hätten keine Bewegungsdaten, und das
    nötige Wackeln der Kamera träfe auch die Tiefenkopie für den Schwarz-Weiß-Look. Vermutung: viel Aufwand, Schlieren wahrscheinlich
- Debug-Sprung "Go to the boss" (F10 → Debug, im Tastenplan `BOSS`), geprüft am 27.12.2026 über den Tastenplan:
  - Raum 0x201: Punkte 2.000.000 gesetzt, Tor erkannt, Jack steht am Gong; nach A und YES beginnt Rinrins Auftritt
  - Raum 0x301 "Courtyard" (Boss "The Shamans", 2.500.000 Punkte): Tor erkannt, Jack davorgestellt; Bosskampf von dort aus noch nicht gestartet
  - Offen: Klick auf den Menüeintrag selbst; Räume ohne solches Tor (reine Bosskämpfe) warten bis zum Verlassen des Levels
- Tutorial in "Central Station" bis zum Ende gespielt (27.12.2026, Testprogramm mit Tastenplan statt Hand, Tastatur, meist vierfaches Tempo). Kein Spielfehler gefunden:
  - In einem Durchgang vom Anfang an (zwei Läufe): Schläge, Säge, Salto, Sprung, Schrotthaufen, A- und B-Finisher, Packen und Werfen, Reifen werfen,
    Reifen über den Gegner, Schild, Stachelwand
  - Ab der jeweiligen Lektion (`WIICOMPILED_TUTORIAL_LESSON`): Punkteprüfung mit Reifen, Schild und Stachelwand dreimal bestanden (33.000 bis 60.000 Punkte);
    Kiste, Ballon und Taste "oben" (Leben 2 auf 3), das Tor fällt, danach kommt "200.000 Punkte" mit echten Gegnern
  - Testhilfen: Leben aufgefüllt, Jack teils versetzt (auch mit dem Gegner in der Hand vor die Stachelwand). Ein Lauf ganz ohne Hilfen und Sprünge fehlt
  - Steht ein Gegner näher als etwa 2 m, hebt A den Reifen fast nie auf (Messung); vermutet: A packt dann den Gegner. Mit der Wii nicht verglichen
- Lange Pause, geprüft am 27.12.2026: Nach etwa 5 Minuten ohne Eingabe trennt das Spiel die Fernbedienung und zeigt "Communications with the Wii Remote
  have been interrupted". Ein Druck auf A holt die virtuelle zurück, das Tutorial läuft an derselben Stelle weiter (ein Lauf, vierfaches Tempo).
  Mit echter Fernbedienung und mit Gamepad nicht geprüft
- Schwünge der virtuellen Fernbedienung: Ein Schwung, der während eines laufenden kam, ging verloren. Jetzt folgt er direkt danach
  (`virtual_swing.h`). Die Duelle verlangen schnelles Schütteln von Fernbedienung und Nunchuk; davor gewann das Testprogramm sie nur manchmal,
  ob die Änderung die Quote verbessert, ist nicht gemessen
- Highway (106) in normalem Tempo: 30 FPS in 8 Bildern über 50 s. Die 24 FPS im Vorlauf kamen vom vierfachen Vorspulen
  Ob die Level durchspielbar sind, ist offen
- Fotoläufe haben einen eigenen Ordner `work/test` mit frischem Speicherstand; der Spielstand in `work/run/nand` bleibt unberührt.
  `WIICOMPILED_INPUT_LIVE` nennt eine Datei mit den gerade gehaltenen Tasten, für Testprogramme
- Vorspulen für Testläufe (`VORSPULEN`, `tools/zeitraffer.c`): Uhr und Pausen vierfach schneller, gemessen 120 Schritte pro Sekunde.
  Wirkt nur mit `run_game.sh foto`, im normalen Spiel nicht vorhanden
- Verdacht: `f1` bis `f8` als Argumente bei Aufrufen über Zeiger könnten dasselbe Problem haben, nicht untersucht
- B überspringt die Eröffnungsszene des Levels (`8016D08C`), Plus und Minus tun das nicht
- Virtuelle Fernbedienung mit den WiiBrew-Seiten zu Wiimote und Nunchuk verglichen: Aufbau der Tasten- und Bewegungsdaten gleich.
  Berichtsarten `0x3E`/`0x3F` fehlen; ob das Spiel sie nutzt, ist nicht geprüft
- `tools/run_game.sh foto` läuft stumm (`SDL_AUDIO_DRIVER=dummy`)
- Achtung: Ein anderes Lesetempo ab Programmstart verschiebt `enemyRSO.rso` (gemessen: `80D34D20` statt `81549860`), dann passt die Übersetzung nicht
- Behoben: Absturz im ersten Level. Die Laufzeit überschrieb vor Zeichenbefehlen das Format der Normalen mit dem Standardwert
  (`gx_fifo.cpp`, `ApplyAuroraVtxStateForRawBegin`), dadurch 56 statt 32 Byte je Eckpunkt. Auslöser im Spiel: `801F1B44`
- Behoben: `80371740` (`GXSetVtxAttrFmtv`) fehlte in der Zuordnung, `80371904` (`__GXSetVAT`) war falsch zugeordnet
- Behoben: `803244C4` ist `NANDMoveAsync`, war aber als `NANDGetLength` zugeordnet; das Speichern wurde dadurch nie fertig

## In M1 behobene Übersetzerfehler
| Fehler | Wirkung im Spiel |
|---|---|
| Zustandsfreie Funktionen brauchten doch den CPU-Zustand (`0x801126D4`) | Übersetzung brach ab |
| `ps_mr` übernahm einen einfachen Wert ungewandelt als Paar | falsche Werte in 5 Funktionen: `800ABA68`, `800ABDE0`, `800B37C4`, `81269C28`, `81269EBC` |
| `fres` las nur `float` statt des vollen Double | 3 Stellen im Maschinencode (12 im erzeugten Code durch Einbettung), Auswirkung nicht untersucht |
| `stfd` schrieb nach `fres` oder `ps_*` das gepackte Paar | keine Stelle im Vergleich alt/neu gefunden |
| Laufzeithelfer änderten den CPU-Zustand am Compiler vorbei (`restrict`), sichtbar bei `mcrxr` | 302 Aufrufe abgesichert, kein Fehlverhalten nachgewiesen |
| 4 Funktionen aus nur einem `blr` fehlten in der Funktionsliste (Mangel A) | Aufruf über Zeiger hätte abgebrochen: `80128DA0`, `801A2948`, `8038D6EC`, `80397344` |
| Double-Faktor wurde vor `ps_sel`/`ps_muls0` auf `float` gerundet (Mangel B) | Vektor-Normierung `80306C04` lag um 1 Einheit in der letzten Stelle daneben |
| `fres` lieferte NaN für subnormale Doubles bei NI=1 (Mangel C): Clang ersetzte einen Bitvergleich durch einen Gleitkommavergleich | behoben mit `-fdenormal-fp-math=dynamic`, Auswirkung im Spiel nicht untersucht |

## Zugelassene CPU-Abweichungen
Die genauen Regeln und Anzahlen gibt `tools/cputest/run.py` aus. Ungeklärt gegenüber echter Hardware sind zwei davon:
winzige (subnormale) Eingaben bei gesetztem FPSCR[NI] (jeder Wert muss dem von Dolphin mit dieser Eingabe oder mit 0 gleichen), und Ergebnisse genau auf der kleinsten normalen Zahl.

## Vermutet
- Pointer wird nicht gebraucht (Aussage von MadWorldDecomp, nicht nachgeprüft)
- RSO-Weg funktioniert zur Laufzeit (madworldsource berichtet das für die US-Version)

## Offen
- 61 Laufzeit-Symbole, die der übersetzte Code braucht, liefert erst die Laufzeit in M2
- `80230600` (Aufrufer `801E6D0C`, `801E6D60`): Im Zustand 0 liest das Original den letzten Eintrag der vorigen
  Sprungtabelle (`802305E8`), die Übersetzung bricht dort ab. Vom Prüfer gefunden; ob der Zustand vorkommt, zeigt M2
- Rundungsarten außer "zur nächsten" fehlen (`STUBS.md`). Im Spiel schreiben nur Debugger- und Systemroutinen FPSCR ganz
- Nicht unterstützt: `bso`/`bns` (der Übersetzer überspringt solche Funktionen mit Meldung). MadWorld nutzt sie nicht
- Sieben Testdateien des Übersetzers sind wie im Original ausgeschlossen (`Translator.Tests.csproj`), darunter
  `PpcRuntimeHelperTests.cs`, dessen Testgerüst nicht mehr zur Laufzeit passt
- Schärferes Bild, geprüft am 27.12.2026: MadWorld kopiert sein fertiges Bild als Textur, dabei mischte der Flimmerfilter der Wii Nachbarzeilen hinein.
  Bei höherer Auflösung entstanden daraus Geisterlinien an waagerechten Kanten. Auroras Schalter galt nur für `GXCopyDisp`, jetzt auch für Texturkopien
  (`patches/aurora/0003`). Standard ist scharf, das Wii-Bild gibt es unter GRAPHICS mit "Soft picture like on the Wii". Verglichen im Tutorial in 1440p
  bei 4x, dazu Asian Town in 1x angesehen. Nicht geprüft: übrige Level, Videos, Effekte, die den Filter brauchen könnten
- HD-Texturen, geprüft am 27.12.2026: Das Spiel vergrößert seine Texturen beim Laden selbst (GRAPHICS, "HD textures": aus, 2x, 4x; Standard 4x)
  - `patches/aurora/0004`: Die Grafikkarte vergrößert und zieht harte Kanten nach, ohne KI. Erst nach 4 gleichbleibenden Bildern (Videos bleiben außen vor),
    höchstens 8 Millionen Bildpunkte je Bild, Seite höchstens 2048, höchstens 1 GB; darüber weichen lange unbenutzte Texturen
  - Eigene Dateien haben Vorrang (Ordner `texture_replacements` neben der Config, Namen wie bei Dolphin, DDS oder PNG, nur beim Start gelesen).
    Geprüft mit eingefärbten Testtexturen in beiden Formaten. Ausgeben geht über den Menüpunkt "Save the game's textures as files"
  - Gemessen in 1440p bei 4x Auflösung: Asian Town GPU 3,18 gegen 3,78 ms je Bild, Grafikspeicher 1102 gegen 2043 MB. Tutorial: 97 Texturen, 723 MB (2x: 348 MB)
  - Ruckeln: beim Laden von Asian Town mit und ohne je 3 Bilder über 50 ms; die ersten 32 s zweimal gemessen, ohne 6 und 3, mit 5 und 4
  - Rundgang am 27.12.2026 bei 4x in 1440p (Levelsprünge, je Level nur der Anfang, Bilder angesehen): alle Kampflevel außer 0x405 und 0x406,
    dazu Titel, Spielstände, Hauptmenü, Optionen, Mehrspieler-Anmeldung, Karte und Gebietsauswahl. Keine Bildfehler, keine Fehlermeldung.
    Highway (0x106) nur in der Eröffnungsszene, Tower und Ring of Madness (0x502, 0x503) nur in der Kamerafahrt gesehen
  - Bis zu sechs Levelwechsel hintereinander blieben unter 1 GB, die Meldung "budget" kam nie
  - Nicht geprüft: Minispiele, Level über den Anfang hinaus, schwächere Grafikkarten, Windows
  - `tools/make_hd_textures.py` macht dasselbe mit Dateien, als Ausgangspunkt für eigene Texturen
  - Schrift und Anzeigen getrennt (28.12.2026, `patches/aurora/0009`): erkannt an der Zeichnung ohne Perspektive. Ihre Bögen (1024 x 1024) wurden bei "4x" nur verdoppelt, ab 1300 Zeilen Bildschirmhöhe gehen sie jetzt bis 4096,
    mit eigenen 512 MB; ohne Platz bleibt es beim Doppelten. In 1440p verglichen (Menü, Boss-Tafel, Kampf in Asian Town): Text und Anzeigen schärfer, Speicher 904 gegen 1274 MB, Bildzeiten gleich
- `tools/patch_aurora.sh` vergleicht jetzt den ganzen Stand, weil sich Patch 1 und 4 dieselbe Datei teilen
- Steuerung, geprüft am 27.12.2026: zwei Gamepad-Belegungen ("As shown" und "Modern"), Tastatur mit Maus, jede Taste unter CONTROLS änderbar
  (`control_logic.h` Regeln mit Tests, `controls.cpp` Geräte und `[controls]` in der Config). Die frühere Seite stellte nur den GameCube-Controller
  von Mario Kart Wii ein und wirkte in MadWorld nicht
  - Laut Eingabeprotokoll kommen beide Belegungen richtig an (Gamepad nur innerhalb des Spiels simuliert), Tastatur und Maustasten mit echten Ereignissen (XTest),
    vom Titel bis in den Kampf in Asian Town. Umlegen, Umschalten und Speichern im Menü geprüft
  - "Modern" braucht die Unterscheidung Menü oder Kampf: `DebugRooms::InFight()` liest Raum, Zwischensequenz und das Pausemenü (`805C9D28`, 2 = offen, `80246ED0`)
  - Packen hält A mindestens 0,4 s. Was beim Schließen des Setup-Menüs noch gedrückt ist, kommt nicht im Spiel an. Esc ist Pause, Beenden über F10 und QUIT GAME
  - Mauswischen: vier Richtungen auf einem virtuellen Bildschirm (Xvfb) mit demselben Code richtig erkannt. In gamescope verfälscht XTest die Mausbewegung,
    darum im Spiel nicht von Hand geprüft; ob sich die Empfindlichkeit gut anfühlt, ist offen
  - Vibration, geprüft am 27.12.2026 mit einem nur im Spiel vorhandenen Gamepad: Das Spiel schaltet den Motor der Fernbedienung an und aus, im Bosskampf
    20-mal in 30 s, jedes Mal kam es beim Gamepad an. Wer mit Tastatur und Maus spielt, hört vom Gamepad nichts (13-mal gewollt, 0-mal gebrummt), beim Öffnen
    des Setup-Menüs geht der Motor sofort aus. Stärke einstellbar (`[controller] rumble_strength`, 0 bis 100, sonst 60) mit kurzer Probe.
    `WIICOMPILED_INPUT_TRACE=1` protokolliert es. Wie es sich am echten Gamepad anfühlt und die Vibration einer echten Wiimote: offen
  - Offen: echtes Gamepad, echte Wiimote, Duelle und Finisher von Hand, Steuerkreuz-Funktionen im Spiel (Aufheben, Waffenwechsel) am Bild
  - Aus der Seite CONTROLS im Spiel: Plus, 1 und 2 haben dort keine Aktion
- Tastenanzeigen passend zum Gerät, geprüft am 27.12.2026: Statt der Wii-Symbole zeigt das Spiel Gamepad-Tasten oder Maus und Tastatur, je nachdem, was zuletzt
  benutzt wurde und wie es belegt ist (`prompts.cpp`; wählbar unter CONTROLS → "Button symbols", `[controls] prompts`)
  - Die Symbole liegen in Bildtafeln (`etc/core_*.idd`, je Sprache an anderer Stelle). `tools/make_prompt_table.py` listet Prüfsumme und Rechteck auf,
    `patches/aurora/0006` lässt beim Laden eigene, im Programm gezeichnete Bilder darüberlegen. Auch ohne Texturvergrößerung
  - Im Bild gesehen: Titel, Menüs, OPTIONS → CONTROLS (Tastatur, "Modern"), "PICK UP" im Level, Schwung-Anzeige im Tutorial von selbst. Alle Schwungrichtungen,
    Nunchuk und Kreisen nur per Testhilfe eingeblendet (Speicher des Testlaufs beschrieben), dabei überlagerten sich mehrere Anzeigen durch die Testhilfe
  - Wechsel im laufenden Spiel: simuliertes Gamepad → echte Taste (XTest) → Gamepad, Titelbild wechselt jedes Mal mit
  - Offen: echtes Gamepad, PlayStation- und Nintendo-Beschriftung am Gerät, echte Wiimote (soll die Wii-Symbole behalten), Anzeigen auf dem Motorrad
    im echten Ablauf (Duell und Schlussangriff bei Little Eddie am 28.12.2026 im Bild gesehen, mit Tastatur und Maus: Strg und Maus), diese Bildanzeigen in anderen Sprachen als Englisch (nur Tabelle geprüft).
    "1" und "2" haben keine Belegung und behalten ihr Wii-Symbol
- Texte passend zum Gerät, geprüft am 27.12.2026: Wo Tutorial und Hinweise "A Button", "Wii Remote" usw. sagen, steht jetzt das Symbol der belegten Taste
  - `tools/make_text_prompts.py` erkennt die Zeichen jeder Schrift am Bild und findet so 293 Stellen in den Textpaketen `case*/idpac_*.dat` (vier Sprachen).
    `text_prompts.inc` enthält nur Prüfsummen, Stellen und freie Plätze auf den Schriftbögen. `hle/text_prompts.cpp` ersetzt die Textsuche `80183F68`
    und tauscht die Wörter gegen ein zusätzliches Zeichen, dessen Bild `prompts.cpp` auf den Schriftbogen legt
  - Im Bild gesehen: "Press the …" und "swing the …" im Tutorial mit Tastatur/Maus und Gamepad, geänderte Belegung (J, LB), Umlegen auf K, während der Text
    offen ist (Tastenerfassung des Menüs per Testbefehl `BIND=0` gestartet), Einstellung "wii" zeigt den Originaltext, Raumwechsel 104 → 103 → 104
  - Französisch, Italienisch, Spanisch: je zwei Texte im Bild, indem eine Test-Disc die Tutorialdatei der Sprache unter dem englischen Namen hatte
  - Offen: übrige Texte im Bild (nur ihre Fundstellen gelesen), Wechsel auf "wii" bei offenem Text (zeigt dann Ersatzsymbole), echtes Gamepad.
    `idpac_ce00_fr/it` haben zwei Schriftbögen und bleiben, wie sie sind
- Tonaussetzer, behoben am 27.12.2026: Zwischen Spiel und Tongerät lag kein Vorrat. Lief das Gerät minimal schneller als die Uhr, war die Warteschlange
  ständig leer, lief es langsamer, lief sie voll und Ton ging verloren. Jetzt hält `audio_queue_control.h` 60 ms Vorrat und regelt das Tempo um höchstens 0,5 % nach
  - Gemessen über 85 s (Logos, Menü, erstes Level) mit SDLs Datei-Ausgabe, je ein Lauf. Gerät etwa 0,3 % zu schnell: vorher 111 Mal leer, jetzt 1 Mal
    (beim Laden des Levels). Gerät minimal zu langsam: vorher 5 Sprünge durch verworfenen Ton, jetzt 0. Unter künstlicher Last (4 Prozesse auf 2 Kernen) nie leer,
    aber einmal voll (Grund nicht geklärt, in einer stillen Stelle)
  - Der Ton kommt dadurch etwa 60 ms später. Nicht geprüft: echte Lautsprecher, Lippen und Bild dazu, Windows
  - Berichtigung: Die frühere Angabe "67 Lücken im Abspann" war mit falscher Abtastrate (32000 statt 44100 Hz) und zu grober Schwelle gerechnet
  - Titelbild still: gehört so. Dolphin gibt nach den Logos ebenfalls 45 s lang keinen Ton aus, auch nicht nach A. Das Spielstand-Menü ist nicht einzeln verglichen
- Aus dem Setup-Menü entfernt, weil ohne Wirkung in MadWorld: "Disable bloom" (hing an einer Funktion von Mario Kart Wii) und
  "Disable copy filter" (Logo am Titelbild Punkt für Punkt gleich). Letzteres kam am 27.12.2026 repariert zurück, siehe "Schärferes Bild"
- Logo-Videos: Ton und Gleichlauf mit dem Bild nicht geprüft. `movie/mw_arcade.thp` (1471 Bilder) ist kein Vorspann: Den Film lädt eine Bildfläche in der Spielwelt
  mit der Marke `_MV` im Namen (`802167C8`). Gefunden ist sie nur in `c501.dat` und `ca04.dat` (Raum `501` The Strip, `A04`; gesucht in den Dateien, soweit sie nicht gepackt sind).
  Beim kurzen Umsehen am Anfang von The Strip nicht entdeckt, der Film ist also weiter ungesehen
- Behoben am 27.12.2026: `GXGetCullMode` (`80372A44`) gibt jetzt den zuletzt gesetzten Wert zurück (`gx_pixel.cpp`). Vorher las es einen Wert, den die Laufzeit nicht pflegt,
  und `802CF7A4` stellte nach dem Zeichnen das Falsche wieder her. Gelesen und gebaut; Raum `201` und The Strip sehen danach normal aus, aber eine Stelle, an der man den Unterschied sieht, ist nicht bekannt
- Behoben am 27.12.2026: Startwerte im Systemspeicher wie in der [Memory Map](https://wiibrew.org/wiki/Memory_map): `0x800000CC` = 1 (PAL), App-Typ `0x80003184` = `0x80`,
  `0x80003194` = 0. Im laufenden Spiel nachgelesen (Raum `201` und `501`). Start, Menü und Level gehen, The Strip läuft weiter mit 30 Bildern je Sekunde (Mittel 33,4 ms, 40 s lang gemessen)
- `/dev/es` Befehl 27 (`ES_DiGetTicketView`) fehlt in der Laufzeit und wird mit einem Fehler beantwortet, steht in `STUBS.md`. Gelesen: Einziger Zweck beim Start ist die Spielzeitgrenze
  aus dem Ticket (`80304B70`). Bei jedem Fehler springt die Funktion ans Ende und setzt keine Grenze, genau wie bei einem Ticket ohne Grenze
- Laufzeittests (`tools/test_runtime.sh`, ohne die GX-Tests): 47 von 47 laufen durch. Drei ließen sich seit früheren Umbauten nicht mehr bauen (`system_bridge`, `fiber_manager`, `audio_backend_ownership`), repariert am 27.12.2026
- `GXLoadTexObj` lehnt Texturobjekte `806A1A58` und `806A1B18` ab (`no-metadata`), etwa 64 Meldungen je Lauf, danach schweigt das Protokoll.
  `8025BC64` richtet sie ein; in Speicherabbildern von Titel, Karte und Level sind sie gefüllt. Vermutlich nur vor dem Einrichten leer und harmlos
- Echtes Breitbild (`wide_screen.cpp`, Auswahl „Seitenverhältnis: Wie der Bildschirm (21:9)“, sonst 16:9 oder 4:3 mit Balken; Format wird erkannt, im Menü mit 21:9 und 16:10 geprüft). Das Spiel zeichnet weiter
  in 640x448, das wird auf das ganze Fenster gestreckt; Kamera und Anzeigen werden vorher um denselben Faktor gestaucht.
  Ausblenden am Rand (`ckBoundingBox`, `ckBoundingSphere`) und Zielmarken (`get2DPos`) nutzen dieselbe Kameramatrix und gehen mit.
  Flächen über das ganze Bild füllen es weiter, Teile, die außerhalb warten, bleiben draußen, Blenden am Rand reichen bis zum neuen Rand.
  Geprüft mit Bildern: 21:9 (Titel, Speicherauswahl, Ladebild, Vorspann, VS-Bild, Kampf, Motorradfahrt; auch in 3440x1440),
  32:9 (VS-Bild, Level), 16:10 (Vorspann, VS-Bild, Kampf), 16:9 wie vorher. Am 27.12.2026 in 21:9 dazu: Pausemenü mit Karte und Spielprotokoll,
  Weltkarte, Levelauswahl, Abspann, Einführungen von sechs Bonusrunden, Zwei-Spieler-Bild, Kettensägen-Duell gegen Von Twirlenkiller. Offen: Duelle der anderen Bosse,
  Umschalten im laufenden Spiel, Marken über Gegnern ganz außen
- Option „Zwischensequenzen im Originalformat“ (`original_cutscenes`, sonst aus): Solange das Spiel eine Szene in Spielgrafik zeigt
  (`DebugRooms::InCutscene`, dieselbe Marke wie `IsDemoMode`), gilt 16:9 mit Balken. Geprüft in 21:9 mit Bildern: Szene vor dem Boss und Vorspann
  mit Balken, Kampf danach breit. Videos behalten ihr Format immer.
  Das Spiel führt auch Duelle als Szene. Damit sie breit bleiben, zählt eine Szene zum Kampf, wenn im selben Raum in den letzten fünf Minuten
  Boss-Energie (1F) zu sehen war (`WideScreen::InBossFight`); geprüft mit zwei gewonnenen Duellen (Bossleben als Testhilfe gesetzt).
  Folge: Auch die Siegszene im Bossraum bleibt breit (nicht angesehen). Finisher an normalen Gegnern mit der Option: nicht geprüft
- Lage der Anzeigen im breiten Bild: Regler „Anzeigen zum Rand“ (`displays_to_edge`, 0 bis 100 %, sonst 100). Jedes gezeichnete Teil verweist auf
  seine Daten in der Liste `IDT` von `etc/core_*.idd`; die Nummer darin sagt, zu welcher Anzeige es gehört (`SideOf` in `wide_screen.h`):
  24 Karte, 36 Deathwatch, 37 Tacho, 1F Boss-Energie links; 1D Punkte, 25/26/27 Energie und Waffe, 39 Leben, 18 Punkte für Treffer, 4A Hinweistafel rechts,
  1C Zeit- und Punktetafel der Bonusrunden mit den Ziffern 06 und 47 rechts oben, 33 Leisten im Zwei-Spieler-Bild rechts.
  Geprüft mit Bildern in 21:9: Kampf, Motorrad, Tutorialtafel, Boss Rinrin, Regler auf 0 und 100, Tafel in „Road Rampage“, zwei Spieler in „Death Press“. `28` rechts oben ist nur aus der Lage geschlossen.
  Welche Anzeige welche Nummer hat, zeigt `WIICOMPILED_DISPLAY_TRACE=1`. Nicht zugeordnete bleiben in der Mitte, auch die Uhr zwischen zwei Spielern.
  Tafeln der anderen Bonusrunden im Einzelspieler nicht angesehen
- Bildrate bei der Fernbedienungs-Meldung: einmal 44 bis 48 gesehen, beim Prüfer 49,5 bis 50
- Modulprüfung läuft nur beim Freigeben der Interrupts und nach dem ersten Erfolg nie wieder; besser direkt beim Binden
- Weckt ein zugestellter Interrupt einen wichtigeren Thread, wechselt die Laufzeit erst am nächsten Planungspunkt. Beim Warten aufs nächste Bild
  ist das behoben (Tonfehler, siehe oben), beim Warten auf die Grafik noch so
- NAND: Öffnen und Schließen sind ersetzt, Lesen, Schreiben, Anlegen, Verschieben und Löschen laufen übersetzt.
  Anlegen eines Spielstands und Laden klappen
- 216 Zuordnungen in `sdk_map.txt` haben keinen unabhängigen Namen als Gegenprobe

- Audio: `.rsd`/`.rsp` ohne lesbaren Kopf; Archive: `DAT`, `CPK` (Inhalt verschleiert). Aufbau ungeklärt
- Seitenverhältnis, selbstmodifizierender Code
