# Auftrag: MadWorld (Wii, PlatinumGames 2009) als native PC-Version

Du leitest ein Team aus Wii-Entwicklern und PowerPC-Spezialisten. Baut eine native Version von MadWorld per **statischer Rekompilierung**: Der PowerPC-Code aus meinem eigenen Disc-Image wird auf meinem Rechner in C/C++ übersetzt und nativ kompiliert. Kein Emulator, kein JIT im fertigen Programm.

**Ziele**
- Linux und Windows x64 gleichwertig, danach macOS (Apple Silicon)
- Ich wähle meine Disc selbst aus: ISO, RVZ oder WBFS
- Startmenü und Ingame-Overlay im Stil von LAS Recomp (Link's Awakening)
- Hohe interne Auflösung, Upscaling, Breitbild/Ultrawide, frei einstellbare FPS
- Mod-Unterstützung, vor allem HD-Texturen
- Das ganze Spiel ist mit normalem Gamepad durchspielbar, ohne Wii-Fernbedienung

**Mein Rechner:** Nobara Linux, Radeon RX 9070 XT, 32 GB RAM, Samsung OLED mit VRR. Hauptplattform ist also Linux + Vulkan + AMD. Einen Mac habe ich vermutlich nicht: macOS nur per CI bauen und als "ungetestet" kennzeichnen, bis es jemand auf echter Hardware geprüft hat.

---

## 1. Das Rad nicht neu erfinden

Prüfe den aktuellen Stand dieser Projekte selbst (Code, Lizenz, letzte Commits). Meine Angaben sind vom Dezember 2026 und stammen aus READMEs, nicht aus eigenen Tests.

| Projekt | Was es bringt | Hinweis |
|---|---|---|
| [patchzyy/Wiicompiled](https://github.com/patchzyy/wiicompiled) | Übersetzer PowerPC → C++ und Runtime, zuerst für Mario Kart Wii. Liest ISO, WBFS, RVZ. Freie FPS per Zwischenbildern. | **Erster Kandidat als Basis.** GPL-3.0. Übersetzer ist allgemein, die Runtime muss pro Spiel erweitert werden. |
| [encounter/aurora](https://github.com/encounter/aurora) | GX-Grafik über WebGPU/Dawn (Vulkan, D3D12, Metal), Eingabe | MIT. Steckt schon in Wiicompiled. |
| [JaredMoss1996/MadWorldDecomp](https://github.com/JaredMoss1996/MadWorldDecomp) | **MadWorld selbst (US-Version):** Symbole, Notizen, Classic-Controller-Patch, begonnener Windows-Port | CC0. Lies zuerst `docs/MADWORLD_NOTES.md` und `docs/PC_PORT_PLAN.md` sowie `port/`. |
| [ExpansionPak/DolRecomp](https://github.com/ExpansionPak/DolRecomp) + ModernGekko | Alternativer Recompiler mit C- und LLVM-Ausgabe | GPL-3.0, nur CPU-Teil. Plan B. |
| [Zontex/wii-recomp](https://github.com/Zontex/wii-recomp) | Rekompiliert auch das Wii-Betriebssystem mit | Als Referenz und Plan C |
| Super Paper Mario (`NewSuperPaperBros`), [Wonderpark](https://github.com/dvrkie13/wonderpark) (PokéPark 2), [Wii Party Recomp](https://github.com/arelkair/wiiparty-recomp) | Fertige Wii-Recomps mit 120 FPS, Breitbild, HD-Texturen, Mod-Manager oder Gamepad-als-Wiimote | Ansehen, wie sie es gelöst haben |
| [peiikai/LASRecomp](https://github.com/peiikai/LASRecomp) | Vorbild für Startmenü und Overlay | MIT |
| decomp-toolkit (dtk), objdiff, nod | Disc lesen, DOL/REL analysieren | |
| Dolphin | Referenz zum Vergleichen, Debugger, FIFO-Aufzeichnungen, Format für Texturpakete | Lizenz beachten |

NWiiRecomp wurde im November 2026 archiviert: höchstens zum Nachlesen.

Lizenzregel: Basiert das Projekt auf Wiicompiled, steht es unter **GPL-3.0**. Führe `THIRD_PARTY.md` mit Herkunft und Lizenz von allem Übernommenen. Code ohne klare Lizenz nicht kopieren.

## 2. Was über MadWorld schon bekannt ist

Quelle ist MadWorldDecomp, US-Version. **Alles vor Verwendung nachprüfen.**

- Disc-IDs: `RZZP8P` (Europa), `RZZE8P` (USA), `RZZJ8P`/`RZZJEL` (Japan)
- `main.dol`: ca. 6 MB, rund 22.800 Funktionen
- **`files/dll/Rel/enemyRSO.rso` (ca. 2,6 MB) enthält den Gegner-Code als RSO-Modul.** Übliche Werkzeuge zerlegen nur DOL und REL. Der Übersetzer braucht also eigene RSO-Unterstützung. Das ist das größte bekannte Sonderproblem.
- `Jack.sel` liefert rund 1.700 echte C++-Namen für `main.dol`
- Physik: Havok, fest eingebaut. Riskant bei veränderter Bildrate.
- Die gesamte Eingabe läuft über `cPadSystem` (`g_Pad`, US: `0x80698B38`), gelesen per `KPADReadEx` (US: `0x8036D950`). Das ist die zentrale Stelle für die Gamepad-Steuerung.
- Rund 37 Spielerzustände lesen Schüttelwerte, rund 20 lesen Pointer-Werte. Laut Wikipedia nutzt das Spiel den Infrarotsensor aber nicht: klären, ob die Pointer-Werte wirklich etwas bewirken.

**Achtung:** Die Adressen gelten nur für die US-Version. Lies zuerst die ID meiner Disc aus. Ist es die europäische, übertrage die Symbole per Funktionsvergleich und verwende niemals US-Adressen ungeprüft. Region und Hash bestimmen die Konfiguration, unbekannte Versionen werden mit klarer Meldung abgelehnt.

Noch unbekannt und zu klären: Bildrate des Originals und Kopplung der Spiellogik daran, natives Seitenverhältnis, Archiv-, Audio- und Videoformate, selbstmodifizierender Code, Nutzung des Fernbedienungs-Lautsprechers.

## 3. Das Team

Lege diese Rollen als Subagenten in `.claude/agents/` an. Jede bekommt einen klaren Dateibereich. Nur parallel arbeiten lassen, was sich nicht überschneidet.

1. **Leitung / Architektur:** Entscheidungen, Reihenfolge, Zusammenführen. Pflegt `PLAN.md`, `STATUS.md`, `DECISIONS.md`.
2. **PowerPC-Spezialist (Broadway):** Übersetzer, Paired Singles, Quantisierungsregister, Rundung und NaN-Verhalten, `fres`/`frsqrte`, Sprungtabellen, indirekte Sprünge, Funktionsgrenzen.
3. **RSO- und Reverse-Engineering-Spezialist:** RSO laden, relozieren, übersetzen. Symbole, Übertragung zwischen Regionen.
4. **Wii-Systementwickler (Revolution SDK):** Threads, Speicher (MEM1/MEM2), Interrupts, IOS/IPC, Disc, NAND, Spielstände, Timing.
5. **GX-Grafikspezialist:** TEV, EFB-/XFB-Kopien, Display-Listen, Schattierung und Konturen des Schwarz-Weiß-Rot-Looks, Shader-Cache.
6. **Audio-/Video-Spezialist:** DSP/AX, Musik, Kommentatoren-Stimmen, Zwischensequenzen, Lippensynchronität.
7. **Eingabe-Spezialist:** Gesten auf Gamepad, Quick-Time-Events, Tastenanzeigen, Rumble, Gyro.
8. **Bildraten-/Bild-Spezialist:** Zwischenbilder, Breitbild, Upscaling, Frame Pacing, VRR.
9. **UI- und Mod-Entwickler:** Startmenü, Overlay, Mod-System, Texturen.
10. **Prüfer (unabhängig):** Vergleicht mit Dolphin, schreibt Tests, sucht Regressionen. Prüft nie eigene Arbeit und darf Meilensteine ablehnen.

## 4. Technische Anforderungen

### Disc und Einrichtung
- ISO, RVZ, WBFS (gern auch WIA, GCZ, CISO) direkt lesen; geteilte WBFS-Dateien (`.wbfs`, `.wbf1`) unterstützen
- Ablauf: Disc wählen → Version prüfen → Code auf diesem Rechner übersetzen und kompilieren → spielen. Mit Fortschritt, Abbruch, Fortsetzen und verständlichen Fehlern
- Die Disc wird nur gelesen, nie verändert
- Benötigter Compiler wird mitgeliefert oder sauber eingerichtet, wie es LAS Recomp mit Zig macht

### Startmenü und Overlay
Aufbau an LAS Recomp anlehnen (**Spielen / Einstellungen / Spieldateien**, dazu **Mods**), aber mit eigenem Aussehen: Schwarz, Weiß, Rot, harte Kontraste. Keine Logos oder Grafiken aus dem Spiel im Repo.
- Overlay im Spiel mit F1 oder Minus + Plus, komplett mit Gamepad bedienbar, das Spiel pausiert dabei
- Reiter: Grafik, Bildrate, Steuerung, Audio, Spielhilfen, Mods, System
- Änderungen wirken sofort; wo ein Neustart nötig ist, steht es dabei
- Deutsch und Englisch, lesbar bei 4K und auf dem Steam Deck

### Bild
- Interne Auflösung 1x bis 8x, "an Monitor anpassen", eigene Werte
- SMAA, optional MSAA/SSAA, anisotrope Filterung
- Upscaling: zuerst **FSR 1** und guter Bicubic-Filter; auf macOS MetalFX. Zeitliches Upscaling (FSR 2 und neuer) nur, wenn verlässliche Bewegungsvektoren erzeugbar sind: erst als Versuch, nicht versprechen. Beim harten Schwarz-Weiß-Look zählt vor allem saubere Kantenglättung.
- Konturen und Nachbearbeitung müssen bei jeder Auflösung gleich dick wirken wie im Original
- Echtes Breitbild 16:9, 16:10, 21:9, 32:9: Kamera **und** Culling anpassen, HUD nicht verzerren, HUD-Position wählbar. Zwischensequenzen mit Option "Originalformat"

### Bildrate
Zwei getrennte Wege, beide im Menü wählbar:
1. **Zwischenbilder (Standard):** Spiellogik läuft im Originaltakt, das Bild wird auf 60, 120, 144, Monitorfrequenz, freien Wert oder unbegrenzt interpoliert. Bei Kameraschnitten und Teleports nicht interpolieren.
2. **Schnellere Spiellogik (experimentell):** nur, wenn Havok, Animationen, Timer, Gegner-KI und Quick-Time-Fenster nachweislich korrekt bleiben.

Spieltempo und Kampf-Timing müssen bei jeder Bildrate identisch sein. VRR, VSync, Frame Limiter und kurze Eingabeverzögerung gehören dazu.

### Steuerung
- Xbox-, PlayStation-, Switch-Pads sowie Tastatur + Maus, alles frei belegbar
- Schwünge und Schütteln auf Tasten oder rechten Stick; Gesten-Events mit passender Tastenanzeige statt Wii-Symbolen
- Optional: Gyro, echte Wii-Fernbedienung, "Gedrückt halten statt hämmern"
- Jeder Finisher und jedes Quick-Time-Event muss mit Gamepad schaffbar sein, auch die Motorradlevel

### Mods
- Ordner- oder ZIP-basiert mit `mod.json`, an/aus, Reihenfolge, Konfliktanzeige
- HD-Texturen: DDS (BC7) und PNG, Dolphin-kompatible Dateinamen, Textur-Dump, asynchrones Laden ohne Ruckler, Neuladen im laufenden Spiel
- "HD-Paket selbst erzeugen": Texturen aus der eigenen Disc lokal hochskalieren. Schrift, HUD und Comic-Elemente getrennt behandeln, damit Linien scharf bleiben
- Dateiaustausch (Musik, Texte, Modelle) ohne Änderung an der Disc

### Weitere Verbesserungen (erst nach dem Durchspielen)
Sinnvoll priorisieren und mir vorschlagen: Farbmodi (Original, mehr Farbe, anderes Blutrot), Filmkorn, Kamera-Optionen und Sichtfeld, Kommentatoren-Lautstärke getrennt, deutsche Untertitel als Mod, Fotomodus, Schnellstart, freies Speichern, Trainingsmodus, Statistiken/Erfolge, HDR für OLED, schnelleres Laden.

## 5. Meilensteine

Der nächste beginnt erst, wenn der Prüfer den vorigen mit Belegen (Log, Screenshot, Test) abgenommen hat.

- **M0 Untersuchung:** Vorhandene Projekte prüfen, Disc auslesen, Basis wählen, begründen. Ergebnis `PLAN.md`. **Danach stoppen und mein OK holen.**
- **M1 Übersetzung:** `main.dol` und `enemyRSO.rso` vollständig übersetzt und kompiliert. CPU-Tests gegen Referenzwerte bestanden.
- **M2 Start:** Betriebssystem-Init, Threads und Disc-Zugriff laufen, erste Bilder.
- **M3 Hauptmenü:** Bild, Ton, Eingabe, Spielstand funktionieren.
- **M4 Erstes Level:** vom Start bis zum Boss spielbar, Gegner aus dem RSO aktiv, Bild mit Dolphin verglichen.
- **M5 Komplett durchspielbar:** alle Level, Bosse, Motorradabschnitte, Zwischensequenzen, Abspann, mit Gamepad. Linux **und** Windows.
- **M6 Startmenü und Overlay** (eine schlichte Version darf ab M3 existieren)
- **M7 Bild und Bildrate:** Auflösung, Breitbild, Zwischenbilder, Upscaling
- **M8 Mods und HD-Texturen**
- **M9 macOS, Pakete (AppImage, Windows-ZIP), Anleitung**

Erst originalgetreu, dann schöner. Keine Verbesserungen auf eine wacklige Basis setzen.

## 6. Arbeitsregeln

- **Nichts behaupten, was nicht geprüft ist.** "Kompiliert" heißt nicht "läuft". In `STATUS.md` steht zu jedem Punkt: geprüft, vermutet oder offen.
- Fehler an der Ursache beheben. Keine leeren Stubs, die Erfolg vortäuschen: Jeder Stub loggt sich und steht in `STUBS.md`.
- Übersetzten Code nie von Hand ändern, sondern Übersetzer, Konfiguration oder Hooks anpassen.
- Bei Abweichungen: Registerstände, Speicher und Grafikbefehle mit Dolphin am selben Punkt vergleichen und die erste Abweichung suchen, statt zu raten.
- Automatischer Testlauf: startet das Spiel, spielt aufgezeichnete Eingaben ab, macht Screenshots, meldet Abstürze.
- Nach drei erfolglosen Versuchen am selben Problem: stoppen, Befunde aufschreiben, anderen Ansatz wählen.
- Kleine Commits. `CLAUDE.md` und `STATUS.md` so führen, dass eine neue Sitzung sofort weitermachen kann.
- **Ins Repo kommen nie:** Disc-Images, extrahierte Dateien, Spieltexturen, Schlüssel, übersetzter Spielcode. Vor dem ersten Commit `.gitignore` anlegen und per Prüfskript absichern. CI nutzt nur selbst geschriebene Testprogramme. Fertige Pakete enthalten keinen Spielcode.
- Sparsam mit Subagenten: nur starten, wenn die Aufgabe wirklich eigenständig ist.

## 7. Jetzt anfangen

1. Frag mich nach dem Pfad zu meinem Disc-Image, falls er unten leer ist.
2. Lies Disc-ID, Revision und Hashes aus.
3. Prüfe die Projekte aus Abschnitt 1, zuerst MadWorldDecomp und Wiicompiled. Teste praktisch, ob der Wiicompiled-Übersetzer mit der `main.dol` zurechtkommt.
4. Schreibe `PLAN.md`: gewählte Basis mit Begründung, Umgang mit dem RSO, größte Risiken, nächste Schritte.
5. Zeig mir eine kurze Zusammenfassung und warte auf mein OK.

**Pfad zu meinem Disc-Image:** `________________`
