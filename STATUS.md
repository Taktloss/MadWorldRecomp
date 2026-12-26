# STATUS

**Meilenstein M1:** Vom unabhängigen Prüfer am 26.12.2026 im zweiten Anlauf abgenommen (Commit `1afc663`).
**Meilenstein M2:** begonnen. Das Spiel läuft noch nicht: nichts davon ist gebunden (gelinkt) oder gestartet.

## Geprüft (selbst ausgeführt)
- `main.dol` und `enemyRSO.rso` übersetzt: 26.793 Funktionen (22.885 + 3.908), Abschluss ohne Fehler
- Vollständig gegen zwei Listen, die nicht aus der Übersetzung stammen: 22.835 Funktionen aus `MAP.txt` und 3.903 aus den
  Tabellen des RSO. Die 55 weiteren hat der Übersetzer selbst angelegt (Sprungziele und Scheinadressen wie `80120000`)
- Alle 26.793 Funktionen kompiliert (Clang, 536 Bündel, 0 Fehlschläge, 153 s), keine fehlenden oder doppelten Symbole
- Übersetzer-Tests: 1.434 von 1.434 bestanden. Gegentests der Werkzeuge (`tools/tests`): 13 von 13
- CPU-Vergleich, 199.322 Ergebnisse aus 1.329 Testprogrammen gegen Dolphins Interpreter: 186.970 bitgleich,
  12.352 durch benannte Regeln zugelassen, 0 Fehler. Gegen qemu (75.008): 73.133 bitgleich, 1.875 zugelassen, 0 Fehler
- Echte Doubles in Paired-Befehlen: 3 Leser im ganzen Spiel, alle in `80306C04`, alle mit voller Genauigkeit
  (`tools/check_wide_paired.py`; Funktionsargumente, Rückgaben und Stapelplätze verfolgt das Werkzeug nicht)
- RSO-Import `jkRigEvent__7cEm0480F…` bleibt offen und zeigt wie beim SDK-Lader auf `_unresolved`.
  Einzige Verwendung: Eintrag `+0x74` der Methodentabelle von `cEm0480`

### M2 bisher
- Laufzeit und Aurora (`224f70b`) bauen unter Linux ohne Fehler (`libmkw_runtime.a`), noch ohne Spielcode und nie gestartet
- Ersatzfunktionen der Laufzeit sind auf Adressen von Mario Kart Wii ausgelegt. `tools/match_sdk.py` ordnet sie zu:
  Ergebnis in `projects/rzzp8p/sdk_map.txt`, Gegenprobe 209 von 211 richtig. Ob jede Ersatzfunktion zu MadWorlds
  SDK-Fassung passt, ist offen
- SDL ist hier nur mit PipeWire gebaut; die Entwicklerdateien für ALSA und PulseAudio fehlen auf diesem Rechner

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
- EU-Logik läuft mit 25 Schritten pro Sekunde (aus Code und Videotabelle gelesen, nicht gemessen)
- Pointer wird nicht gebraucht (Aussage von MadWorldDecomp, nicht nachgeprüft)
- RSO-Weg funktioniert zur Laufzeit (madworldsource berichtet das für die US-Version)

## Offen
- Ladeadresse des RSO: `0x81200000` in `projects/rzzp8p/recomp.yml` ist ein Platzhalter und muss in M2 gemessen werden
- 61 Laufzeit-Symbole, die der übersetzte Code braucht, liefert erst die Laufzeit in M2
- `80230600` (Aufrufer `801E6D0C`, `801E6D60`): Im Zustand 0 liest das Original den letzten Eintrag der vorigen
  Sprungtabelle (`802305E8`), die Übersetzung bricht dort ab. Vom Prüfer gefunden; ob der Zustand vorkommt, zeigt M2
- Rundungsarten außer "zur nächsten" fehlen (`STUBS.md`). Im Spiel schreiben nur Debugger- und Systemroutinen FPSCR ganz
- Nicht unterstützt: `bso`/`bns` (der Übersetzer überspringt solche Funktionen mit Meldung). MadWorld nutzt sie nicht
- Sieben Testdateien des Übersetzers sind wie im Original ausgeschlossen (`Translator.Tests.csproj`), darunter
  `PpcRuntimeHelperTests.cs`, dessen Testgerüst nicht mehr zur Laufzeit passt
- Laufzeit kennt MadWorld noch nicht: `guest_region.h` und der Übersetzer müssen `sdk_map.txt` verwenden, fehlende
  Funktionen müssen beim Anmelden ausgelassen werden. Auch Adressen von SDK-Variablen sind noch zuzuordnen
- Audio: `.rsd`/`.rsp` ohne lesbaren Kopf; Archive: `DAT`, `CPK` (Inhalt verschleiert). Aufbau ungeklärt
- Seitenverhältnis, selbstmodifizierender Code, Fernbedienungs-Lautsprecher
