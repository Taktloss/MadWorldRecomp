# STATUS

**Meilenstein M1:** Übersetzen, Kompilieren und CPU-Tests erledigt, wartet auf die Abnahme durch den Prüfer.
Das Spiel läuft noch nicht: nichts davon ist gebunden (gelinkt) oder gestartet. Das ist M2.

## Geprüft (selbst ausgeführt)
- `main.dol` und `enemyRSO.rso` übersetzt: 26.789 Funktionen (22.881 + 3.908), Abschluss ohne Fehler.
  Alle 22.830 Funktionen der Symbolliste sind dabei
- Alle 26.789 Funktionen kompiliert (Clang, 536 Bündel, 0 Fehlschläge, 152 s), keine fehlenden oder doppelten Symbole
- Übersetzer-Tests: 1.431 von 1.431 bestanden, davon 10 neue für das RSO mit selbst gebauten Modulen
- CPU-Vergleich, 168.032 Ergebnisse aus 1.013 Testprogrammen gegen Dolphins Interpreter: 158.175 bitgleich,
  9.857 durch benannte Regeln zugelassen, 0 Fehler. Gegen qemu (70.976): 69.196 bitgleich, 1.780 zugelassen, 0 Fehler
- RSO-Import `jkRigEvent__7cEm0480F…` bleibt offen und zeigt wie beim SDK-Lader auf `_unresolved`

## In M1 behobene Übersetzerfehler
| Fehler | Wirkung im Spiel |
|---|---|
| Zustandsfreie Funktionen brauchten doch den CPU-Zustand (`0x801126D4`) | Übersetzung brach ab |
| `ps_mr` übernahm einen einfachen Wert ungewandelt als Paar | falsche Werte in 5 Funktionen: `800ABA68`, `800ABDE0`, `800B37C4`, `81269C28`, `81269EBC` |
| `fres` las nur `float` statt des vollen Double | 12 Stellen, Auswirkung nicht untersucht |
| `stfd` schrieb nach `fres` oder `ps_*` das gepackte Paar | keine Stelle im Vergleich alt/neu gefunden |
| Laufzeithelfer änderten den CPU-Zustand am Compiler vorbei (`restrict`), sichtbar bei `mcrxr` | 302 Aufrufe abgesichert, kein Fehlverhalten nachgewiesen |

## Zugelassene CPU-Abweichungen
Die genauen Regeln und Anzahlen gibt `tools/cputest/run.py` aus. Ungeklärt gegenüber echter Hardware sind zwei davon:
winzige (subnormale) Eingaben bei gesetztem FPSCR[NI], und Ergebnisse genau auf der kleinsten normalen Zahl.

## Vermutet
- EU-Logik läuft mit 25 Schritten pro Sekunde (aus Code und Videotabelle gelesen, nicht gemessen)
- Pointer wird nicht gebraucht (Aussage von MadWorldDecomp, nicht nachgeprüft)
- RSO-Weg funktioniert zur Laufzeit (madworldsource berichtet das für die US-Version)

## Offen
- Ladeadresse des RSO: `0x81200000` in `projects/rzzp8p/recomp.yml` ist ein Platzhalter und muss in M2 gemessen werden
- 61 Laufzeit-Symbole, die der übersetzte Code braucht, liefert erst die Laufzeit in M2
- Nicht unterstützt: `bso`/`bns` (der Übersetzer überspringt solche Funktionen mit Meldung). MadWorld nutzt sie nicht
- `PpcRuntimeHelperTests.cs` ist wie im Original ausgeschlossen; das Testgerüst passt nicht mehr zur Laufzeit
- Wiicompiled-Laufzeit unter Linux noch nicht gebaut, `aurora-main` fehlt
- Audio: `.rsd`/`.rsp` ohne lesbaren Kopf; Archive: `DAT`, `CPK` (Inhalt verschleiert). Aufbau ungeklärt
- Seitenverhältnis, selbstmodifizierender Code, Fernbedienungs-Lautsprecher
