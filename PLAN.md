# PLAN: MadWorld nativ (Stand M0, 26.12.2026)

Freigegeben am 26.12.2026. Abschnitte 1 bis 6 geben den Wissensstand aus M0 wieder, der aktuelle Stand steht in `STATUS.md`.

## 1. Die Disc

| | |
|---|---|
| ID / Revision | **RZZP8P (Europa), Revision 0** |
| WBFS SHA-1 | `2d4ffca9d58e605f99e5e504f7e42c78b337fd1c` |
| `main.dol` SHA-256 | `b8cba249d101d37fd556e18ce59b3525b8b9a08a40c7d0e428ca467d4bffa945` |
| `enemyRSO.rso` SHA-256 | `1fd690da94fbd35d84f0a8659d780a377cc970a7c25174e6e2280edb94e3bbe5` |
| `Jack.sel` SHA-256 | `5c44a99b6c5d47f578dd3059a683ed8be00d68c5c3e222340b54bb13eb17d0fd` |
| Einsprung, r13, r2, r1 | `0x800062F0`, `0x8071F720`, `0x80720720`, `0x807292B0` |

Die Version wird an den Hashes von `main.dol` und RSO erkannt, nicht am Image-Hash (der hängt vom Format ab).

## 2. Entscheidung: Wiicompiled als Basis

| Kriterium | Wiicompiled | wii-recomp (Zontex) | DolRecomp + ModernGekko |
|---|---|---|---|
| `main.dol` übersetzt | ja, 22.879 Funktionen, 0 unbekannte Befehle, **nur mit abgeschalteter Optimierungsstufe** | ja, 26.851 Funktionen, 17 unbekannte Befehle | nicht getestet |
| RSO | **fehlt**, nur REL | **vorhanden**, 5.315 Funktionen übersetzt | nur REL |
| Rechengenauigkeit | `fres`/`frsqrte` wie auf der Hardware; laut README an Geister-Replays belegt | laut eigener Liste unvollständig: `fmadd` nicht fusioniert, 25-Bit-Rundung fehlt, `fres` exakt statt Schätzwert | nicht geprüft |
| Runtime | auf Mario Kart zugeschnitten: 557 Ersatzfunktionen an festen Adressen | spielunabhängig, findet Funktionen per Hash | archiviert am 25.12.2026 |
| Linux x64 | ja, mit AppImage-Skript | ja, laut README vor allem auf macOS entwickelt | ja |
| Freie FPS, Overlay | vorhanden | nicht gefunden | nicht geprüft |
| Aktivität | täglich, 1544 Sterne | letzter Commit 14.12., 15 Sterne | beendet |

**Begründung:** Havok reagiert empfindlich auf Rundungsfehler, deshalb zählt die Rechengenauigkeit am meisten.
Zwischenbilder, Overlay und Linux-Pakete gibt es dort schon. `NewSuperPaperBros` zeigt, dass Wiicompiled auf ein
anderes Spiel übertragbar ist, mitsamt HD-Texturen und Linux-Fassung.
Der Preis sind das RSO und die Neuzuordnung der Ersatzfunktionen.

**Plan B:** wii-recomp, falls die Zuordnung der Ersatzfunktionen in M2 scheitert. Dann muss zuerst dessen
Gleitkomma-Genauigkeit nachgebessert werden.

Beide stehen unter GPL-3.0, Code darf also ausgetauscht werden. **Unser Projekt wird GPL-3.0.**

## 3. Umgang mit dem RSO

1. `enemyRSO.rso` wird beim Einrichten fest an eine Adresse gebunden und wie ein REL übersetzt.
   Vorbild ist `prelink_spm_rel.py`, die Formatkenntnis liefert `translate/modules.py` aus wii-recomp.
2. Die Voraussetzungen stimmen: 76.928 Relokationen in nur 4 Typen (ADDR32, ADDR16_LO, ADDR16_HA, REL24).
   767 von 768 Importen stehen in `Jack.sel`.
3. Offen ist ein Import: `jkRigEvent__7cEm0480F…`. Im RSO-Format darf ein Import ungelöst bleiben; dann springt er
   in `_unresolved`. Einzige Verwendung ist der Eintrag `+0x74` der Methodentabelle von `cEm0480` (RSO-Offset `0x177DDC`).
   Ob das Spiel diese Methode bei diesem Gegner je aufruft, lässt sich erst zur Laufzeit klären.
4. Zur Laufzeit legt das Spiel das Modul per Heap ab. In M2 messen wir die Adresse und halten sie fest. Weicht sie ab,
   bricht das Programm mit klarer Meldung ab.

## 4. Symbole USA → Europa

Beide Versionen haben 22.830 Funktionen in derselben Reihenfolge, **22.824 davon mit gleicher Größe**.
Die sechs Abweichungen (EU-Adressen): `8017FE48`, `80200258`, `8025B534` (Videostart), `802637D8`, `8026EE8C`,
`8026F300` (Bildratenstart).

| Funktion | USA | Europa |
|---|---|---|
| `KPADReadEx` | `8036D950` | `8036D910` |
| `g_Pad` | `80698B38` | `80698AF8` |
| `cPadSystem_updateChannel` | `8020EFC0` | `8020EF2C` |
| `setSwingNavigation` (alle Schwung-Anzeigen) | `8022F284` | `8022F1F0` |
| `cPl0000_frameUpdate` | `802727B0` | `80272770` |
| Bildraten-Intervall setzen | `8026F3A8` | `8026F368` |
| Auf Bild warten | `8026F324` | `8026F2AC` |

Gleiche Position und Größe sind ein starkes Indiz, kein Beweis. Vor Verwendung wird jeweils der Code verglichen.

## 5. Bildrate: Europa läuft vermutlich langsamer

- Das Spiel rechnet einen festen Schritt pro Bild und wartet zwei Videotakte (`fn_8026F368(2)`, einziger Aufruf).
- Der EU-Videostart lädt eine Tabelle mit **PAL, 50 Hz**, 640x528. Das ergäbe **25 Schritte pro Sekunde statt 30**.
  Der Code rechnet dabei weiter mit 60 Hz. Vermutet, in Dolphin noch nicht gemessen.
- Vorschlag: Standard ist 60-Hz-Takt (Tempo wie USA), "Original 50 Hz" bleibt als Option.
- Zwischenbilder sind der richtige Weg. Schnellere Logik ist fast aussichtslos, weil Animationen und Gegner-Timer
  in Bildern zählen (laut Notizen in madworldsource, nicht selbst geprüft).

**Nachtrag 26.12.2026:** Die Vermutung mit 25 Schritten war falsch. Die EU-Version zählt nicht die Bilder, sondern einen eigenen
60-Hz-Wecker (`8026F300`, `8026F2EC`) und macht 30 Schritte pro Sekunde. Eine 50-Hz-Option für das Tempo ist nicht nötig.

## 6. Größte Risiken

1. **Ersatzfunktionen neu zuordnen:** 557 Stellen, viele davon nur für Mario Kart nötig. SDK-Funktionen in MadWorld
   sind meist unbenannt. Gegenmittel: Signaturvergleich, dazu die Hash-Methode aus wii-recomp.
2. **Grafik:** EFB-Kopien für Konturen und Nachbearbeitung. Gegenmittel: Dolphin-FIFO-Vergleich ab dem ersten Bild.
3. **Modul-Adresse des RSO** könnte schwanken, siehe Abschnitt 3.
4. **Optimierungsfehler im Übersetzer:** bei `0x801126D4`. In M1 behoben.
5. **Upstream ändert sich täglich:** Wir legen einen Commit fest (`c097908`) und übernehmen Änderungen gezielt.

## 7. Schritte in M1

1. Git-Repo anlegen, Prüfskript gegen Spieldaten, Rollen in `.claude/agents/`.
2. Wiicompiled mit festem Commit übernehmen, Fehler bei `0x801126D4` an der Ursache beheben.
3. RSO-Vorabbindung mit Tests an selbst gebauten Modulen.
4. `main.dol` und RSO vollständig kompilieren.
5. CPU-Tests gegen Referenzwerte, einschließlich Paired Singles und `fres`/`frsqrte`.

Parallel sinnvoll: in Dolphin Bildrate, RSO-Adresse und Referenzbilder der EU-Version aufnehmen.

## 8. Steuerung (Wunsch vom 26.12.2026, Umsetzung später)

- Echte Wiimote mit Nunchuk bleibt als Steuerung möglich, zusätzlich zu Gamepad und Tastatur. Code dafür ist in der
  Laufzeit vorhanden (`wiimote_host.cpp`), mit MadWorld noch nicht getestet.
- Sinnvolle Standardbelegung für Gamepad und Tastatur, auch für Kettensäge, Schwünge und Finisher. Gemeinsam festlegen.
- Belegung im Einstellungsmenü frei änderbar, für Gamepad und Tastatur.
- Kurz tippen und halten sind bei A verschiedene Aktionen (Schlag, Packen). Auch "FINISH!" bei Bossen verlangt Halten ab etwa 0,27 s:
  bei der Belegung berücksichtigen, zum Beispiel mit einem Hinweis oder einer eigenen Taste fürs Packen.
- Einblendungen im Spiel zeigen die Tasten des Geräts, mit dem gerade gespielt wird: gebaut am 27.12.2026 (STATUS.md).
  Auch die Texte des Tutorials und der Hinweise zeigen die belegte Taste (Stand und offene Punkte in `STATUS.md`).

## 9. Android (Wunsch vom 27.12.2026, erst nach der PC-Version)

- Reihenfolge: zuerst PC-Version fertig (alle Level, Ton, Steuerung), dann Android. Noch nichts davon gebaut oder getestet.
- Vorhanden: ARM-Zweige in der Laufzeit (`ppc_isa_*.h`, `flat_memory.h`, `host_context.cpp`), Android-Teile in Aurora (`platforms/android`).
- Zuerst klären: Der Spielspeicher liegt fest bei `0x100000000000`. Manche Android-Kernel haben nur 39 Bit Adressraum, dort ginge das nicht.
- Danach: Bauen für arm64, CPU-Vergleich (`tools/cputest`) auf ARM, Startbild, Tempo auf einem echten Gerät messen.
- App: Start, Pausieren, Zugriff auf die Spieldateien. Speicherbedarf am PC gemessen: rund 650 MB.
- Steuerung: Bluetooth-Gamepad zuerst, dann Touch; Bewegungssensor für die Schwünge prüfen (siehe Abschnitt 8).
- Keine fertige App verteilen, sie enthielte übersetzten Spielcode. Jeder baut sie am PC aus der eigenen Disc.

## 10. Kompletter Performance-Check (Wunsch vom 27.12.2026, Zeitpunkt entscheidet Claude)

- **Wann:** am Ende von M7, wenn Zwischenbilder und alle Bildoptionen drin sind, und vor den Paketen (M9). Früher würde er veralten,
  weil Zwischenbilder die Last stark ändern. Vorgezogen wird er, sobald ein Level ruckelt oder Spieler Aussetzer melden.
- **Was:** Bildzeiten (Mittel, 99 %, schlechtestes Bild), CPU- und Grafikzeit, Grafikspeicher, RAM, Ladezeiten, leere Ton-Warteschlangen.
- **Wo:** alle Level mit vielen Gegnern und Bosskampf, Motorradlevel, Minispiele, Menüs; dazu ein langer Lauf am Stück (wächst der Speicher?).
- **Womit:** Original, Standard und alles auf Maximum; HD-Texturen aus, 2x, 4x; 1080p, 1440p, 4K; mit und ohne Zwischenbilder; Linux und Windows.
- **Schwächere Rechner:** weniger Kerne und langsamere Grafikkarte, soweit Geräte da sind. Daraus Mindestanforderung und sinnvolle Voreinstellungen ableiten.
- **Vorhanden:** `WIICOMPILED_FRAME_TRACE`, `WIICOMPILED_AUDIO_TRACE`. Bisher gemessen: Tutorial und Asian Town auf einer RX 9070 XT (`STATUS.md`).
