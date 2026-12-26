# Wii: Hardware, Speicher und Betriebssystem

## Eckdaten [W]

| Teil | Wert |
|---|---|
| CPU Broadway | 729 MHz (GameCube-Modus 486 MHz), 32 KB + 32 KB L1, 256 KB L2 |
| Bus | 243 MHz (GameCube-Modus 162 MHz) |
| Zeitbasis | Bus / 4 = 60,75 MHz. Rechnung in unserer Laufzeit: 243 Schritte je 4000 ns [G] |
| Hollywood | Grafik mit 243 MHz, DSP, dazu der ARM-Prozessor Starlet mit 243 MHz, auf dem IOS läuft |
| Speicher | MEM1 24 MB, MEM2 64 MB, Grafikspeicher 3 MB, NAND 512 MB |

GameCube-Spiele rechnen mit 162/4 = 40,5 MHz. Wer das verwechselt, bekommt ein um 1,5 falsches Tempo. [A]

## Adressen [W]

| Bereich | mit Cache | ohne Cache | physisch |
|---|---|---|---|
| MEM1 | 80000000 bis 817FFFFF | C0000000 bis C17FFFFF | 00000000 |
| MEM2 | 90000000 bis 93FFFFFF | D0000000 bis D3FFFFFF | 10000000 |
| Grafikspeicher (EFB) | | C8000000 | 08000000 |
| Register Broadway-Seite | | CC000000 | 0C000000 |
| Register Hollywood | | CD000000 | 0D000000 |
| Locked Cache, 16 KB [A] | E0000000 | | |

Das obere Ende von MEM2 gehört IOS (typisch ab 933E0000).

Registerblöcke [A]: CP CC000000, PE CC001000, VI CC002000, PI CC003000, MI CC004000, DSP CC005000, GX-Schreibpuffer CC008000,
IPC CD000000, DI CD006000, SI CD006400, EXI CD006800, AI CD006C00.

Für eine Rekompilierung: den Bereich CC000000 bis CDFFFFFF sperren und jeden Zugriff laut melden. So fällt sofort auf, welche SDK-Funktion noch nicht ersetzt ist. [G]

## Startwerte im unteren Speicher

Normalerweise füllen Apploader und IOS diese Felder. Eine eigene Laufzeit muss sie selbst setzen, sonst liest das Spiel 0. [W], die Taktwerte und Größen auch in unserer Laufzeit benutzt.

| Adresse | Inhalt |
|---|---|
| 80000000 / 04 / 06 / 07 | Spielkennung (4), Hersteller (2), Disc-Nummer, Revision |
| 80000018 | Wii-Kennzahl 5D1C9EA3 (GameCube: 8000001C = C2339F3D) |
| 80000020 / 24 | 0D15EA5E / Version 1 |
| 80000028 | Größe MEM1, 01800000 |
| 80000030 / 34 | Arena unten / oben (alt) |
| 80000038 / 3C | Dateitabelle der Disc (FST), größte Größe |
| 800000C0 / D4 | aktueller OSContext, physisch / virtuell |
| 800000C4 / C8 | Interrupt-Masken |
| **800000CC** | Video-Norm: 0 NTSC, 1 PAL, 2 MPAL |
| 800000D8 | Kontext, dem die Gleitkommaregister gehören |
| 800000DC / E0 / E4 | Threadliste Anfang / Ende / laufender Thread |
| 800000F0 | gemeldete Größe MEM1 |
| 800000F8 / FC | Bustakt 0E7BE2C0 (243 MHz) / CPU-Takt 2B73A840 (729 MHz) |
| 80000100 bis 800017FF | Ausnahmeroutinen |
| 80003040 | Tabelle der Interrupt-Routinen |
| 800030C8 / CC | erstes / letztes geladenes REL |
| 800030D8 | Systemzeit, 64 Bit, seit 1.1.2000 |
| 80003100 bis 80003110 | MEM1: Größe, gemeldete Größe, Ende, Arena unten / oben |
| 80003118 bis 80003128 | MEM2: Größe, gemeldete Größe, Ende, Arena unten / oben |
| 80003130 / 34 | IPC-Puffer unten / oben |
| 80003138 | Hollywood-Version |
| 80003140 / 44 | IOS-Version (Nummer in den oberen 16 Bit) / Datum |
| 80003180 | Spielkennung noch einmal |
| 80003184 | App-Typ: 80 Disc, 81 Kanal |
| 80003194 | Partitionstyp, normal 0 |

## Betriebssystem im Spiel (Revolution SDK)

Das SDK steckt im Spiel. Es ist ein kleines Betriebssystem mit Threads, kein Zugriff auf ein festes System-ROM.

- **Threads**: 32 Prioritäten, 0 ist die wichtigste. Es läuft immer genau ein Thread, gewechselt wird nur bei Warten, Aufwecken oder Interrupt. [A] Auf dem PC deshalb **Fibers** oder streng abgewechselte Threads verwenden. Echte Gleichzeitigkeit erzeugt Fehler, die es auf der Wii nicht gibt.
- **Zustände** im OSThread: 1 bereit, 2 läuft, 4 wartet, 8 beendet. [G]
- **Interrupts zustellen, sobald das Spiel sie freigibt** (`OSRestoreInterrupts`, `OSEnableInterrupts`), nicht nur am Bildwechsel. Sonst hing bei uns die Pad-Abfrage. [G]
- Weckt ein Interrupt einen wichtigeren Thread, muss danach neu geplant werden.
- Rückrufe (VI, DVD, Wecker, Ton) laufen im Interrupt-Zusammenhang: Sie dürfen nicht warten und brauchen einen eigenen CPU-Zustand. [A]
- `OSSleepThread` in einer Schleife mit Bedingung ist normal. Fehlt das Aufwecken, steht das Spiel, das Bild wird aber oft weiter gezeichnet.
- `OSDisableInterrupts` ist die übliche Sperre im SDK. [A]

## Bildtakt und Tempo

- PAL 50 Hz oder 60 Hz (EURGB60), NTSC 60 Hz. [A] Viele Spiele rechnen mit 30 Schritten pro Sekunde, also zwei Bildtakten je Schritt.
- **Tempo an Spielschritten messen, nicht an der FPS-Anzeige.** Einen Zähler im Spielspeicher über echte Sekunden lesen. Unser Spiel lief 1,6-mal zu schnell und die Anzeige sah gut aus. [G]
- Lädt die Laufzeit viel schneller als die Disc, können Fehler auftauchen, die auf der Wii zeitlich nicht vorkamen (siehe Fehlerfälle). [G]

## Ton [A]

AX mischt Stimmen im DSP, je Block 3 ms (96 Werte bei 32 kHz). Stimmen sind meist DSP-ADPCM: 8 Byte je Rahmen, daraus 14 Werte, 16 Koeffizienten im Kopf.
AI gibt mit 32 oder 48 kHz aus. Einfacher als ein DSP-Emulator ist es, AX als Ganzes zu ersetzen.
