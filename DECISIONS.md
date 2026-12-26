# Entscheidungen

| Datum | Entscheidung | Grund | Stand |
|---|---|---|---|
| 26.12.2026 | Wiicompiled als Basis, wii-recomp als Plan B | Rechengenauigkeit, Zwischenbilder, Linux | genehmigt mit "M1 starten", 26.12.2026 |
| 26.12.2026 | RSO beim Einrichten fest binden | passt zum vorhandenen REL-Weg | genehmigt mit "M1 starten", 26.12.2026 |
| 26.12.2026 | Projekt unter GPL-3.0 | folgt aus der Basis | genehmigt mit "M1 starten", 26.12.2026 |
| 26.12.2026 | Nichts aus `madworldsource` übernehmen | keine Lizenz, enthält laut README auf Originaldaten aufgebaute Dateien | gilt |
| 26.12.2026 | Signalisierende NaN werden beim Laden still (Dolphin: nicht) | Verhalten von Wiicompiled; `psq_st` löscht ohnehin subnormale Werte, taugt also nicht zum Kopieren beliebiger Daten | gilt |
| 26.12.2026 | `stfd` auf den Stack speichert die Rohbits, sonst ps0 als Double | Register-Sicherungen müssen beide Hälften behalten | gilt |
| 26.12.2026 | Zugelassene CPU-Abweichungen stehen als benannte Regeln in `tools/cputest/run.py` | alles andere lässt die Prüfung scheitern | gilt |
| 26.12.2026 | Voller Double in Paired-Befehlen wird nur innerhalb eines Blocks verfolgt | reicht für alle 3 Stellen im Spiel; `tools/check_wide_paired.py` schlägt an, wenn eine Stelle dazukommt | gilt |
| 26.12.2026 | Übersetzter Code braucht mit Clang `-fdenormal-fp-math=dynamic` | NI schaltet zur Laufzeit um; ohne den Schalter wurde aus einem Bitvergleich ein falscher Gleitkommavergleich | gilt |
