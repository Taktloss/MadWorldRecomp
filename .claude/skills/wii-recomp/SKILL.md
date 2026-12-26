---
name: wii-recomp
description: Fachwissen zu Wii und GameCube auf Maschinenebene. PowerPC (Gekko/Broadway, 750CL), Paired Singles, IOS und IPC, Speicheraufbau, DOL/REL/RSO, GX-Grafik, Wiimote, statische Rekompilierung nach C/C++, Decompilation und Fehlersuche. Immer benutzen, wenn es um Wii- oder GameCube-Spiele, PowerPC-Assembler, main.dol, .rel/.rso, Dolphin, decomp-toolkit, Homebrew, Emulation oder einen nativen PC-Port eines Konsolenspiels geht, auch wenn das Wort Rekompilierung nicht fällt.
---

# Wii, PowerPC und statische Rekompilierung

Wissen aus einem echten Projekt (Wii-Spiel als natives PC-Programm) plus nachgelesene Hardwaredaten.

## Woher eine Angabe kommt

- **[G]** geprüft: im Projekt gemessen, getestet oder im Maschinencode gelesen
- **[W]** nachgelesen auf wiibrew.org (Dezember 2026), nicht selbst gemessen
- **[A]** Allgemeinwissen, hier nicht nachgeprüft. Vor wichtigen Entscheidungen am Spiel oder an der Quelle prüfen

Adressen einzelner Spiele gelten nur für genau diese Fassung (Region und Revision). Nie von US auf PAL übertragen.

## Welche Datei wann

| Aufgabe | Datei |
|---|---|
| Assembler lesen, Übersetzer schreiben, Rechenfehler, Aufrufregeln | `references/powerpc.md` |
| Adressen, Startwerte im Speicher, Register, Takte, Threads, Interrupts | `references/hardware-os.md` |
| `/dev/…`, IPC, NAND, Disc, Wiimote, Nunchuk | `references/ios-wiimote.md` |
| DOL, REL, RSO, Symbole, SDK-Funktionen wiederfinden | `references/dateien-symbole.md` |
| Bild falsch, Texturen, Eckpunkte, Befehlsstrom | `references/gx.md` |
| Etwas stürzt ab, hängt, läuft zu schnell oder sieht falsch aus | `references/fehlerfaelle.md` (zuerst lesen) |

Werkzeuge (nur Python, keine Zusatzpakete):
- `scripts/find_spin_loops.py main.dol`: Warteschleifen, die ein PC-Compiler entfernen darf
- `scripts/guest_threads.py mem1.bin symbols.txt`: Threads des Spiels mit Zustand und Aufrufkette aus einem Speicherabbild

## Vorgehen bei einer Rekompilierung

1. **Fassung festnageln.** Spielkennung, Revision und SHA-256 von `main.dol` und allen Modulen. Unbekannte Fassungen klar ablehnen, sonst sucht man Fehler, die nur falsche Adressen sind.
2. **Funktionsliste bauen** (decomp-toolkit) und gegen eine unabhängige Quelle zählen, zum Beispiel Modultabellen. Funktionen, die nur über Zeiger erreichbar sind, fehlen gern, besonders solche aus einem einzigen `blr`.
3. **Übersetzen und alles kompilieren.** Das beweist nur, dass es kompiliert.
4. **CPU bitgenau vergleichen**, bevor das Spiel startet: gleiche Testprogramme durch den Übersetzer, Dolphins Interpreter und qemu (`-cpu 750cl`). Erlaubte Abweichungen einzeln benennen und zählen.
5. **Laufzeit**: Speicher, Threads, Interrupts, Disc, NAND, Grafik, Ton. SDK-Funktionen durch eigene ersetzen, nicht die Hardware nachbauen, wo es geht.
6. **Spielen und messen.** Bilder, Spieltempo in Spielschritten pro Sekunde und Thread-Zustand.

## Regeln, die sich bewährt haben

- **Übersetzten Code nie von Hand ändern.** Er entsteht beim nächsten Lauf neu. Übersetzer, Konfiguration oder Ersatzfunktion anpassen.
- **Jeder Stub meldet sich im Protokoll.** Ein stiller Stub, der Erfolg meldet, kostet später Tage.
- **Ein stehendes Bild mit guter FPS-Anzeige kann ein hängendes Spiel sein.** Thread-Zustände ansehen.
- **Erst die Ursache im Maschinencode, dann die Korrektur.** Vorher ein Test, der rot ist, danach derselbe Test grün.
- **Nach drei erfolglosen Versuchen anhalten** und Befunde aufschreiben. Meist stimmt dann eine Grundannahme nicht.
- **Aus einem anderen Spiel übernommene Laufzeit ist verdächtig.** Mehrere unserer Fehler waren falsch zugeordnete SDK-Funktionen.
- **Spieldaten gehören nie ins Repo**: keine Disc, keine Texturen, keine Schlüssel, kein übersetzter Spielcode. Nur mit der eigenen Disc arbeiten.
