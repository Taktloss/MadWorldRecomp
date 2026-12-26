# GX: Grafik der Wii

Feste Grafikkette mit frei schaltbaren TEV-Stufen, keine Shader. Das Spiel schreibt Befehle in einen Strom (FIFO, CC008000) oder in Display-Listen. [A]

## Befehlsstrom (Nummern mit unserem Code und Aurora abgeglichen [G])

| Byte | Bedeutung |
|---|---|
| 00 | nichts |
| 08 | CP-Register: 1 Byte Nummer, 4 Byte Wert (Eckpunktformate, Feldadressen) |
| 10 | XF-Register: Anzahl−1 (16 Bit), Adresse (16 Bit), Werte (Matrizen, Licht) |
| 20, 28, 30, 38 | XF aus indiziertem Speicher laden |
| 40 | Display-Liste aufrufen: Adresse, Länge |
| 48 | Eckpunkt-Cache leeren |
| 61 | BP-Register: 8 Bit Nummer, 24 Bit Wert (TEV, Texturen, Mischen, Kopien) |
| 80, 90, 98, A0, A8, B0, B8 | Vierecke, Dreiecke, Streifen, Fächer, Linien, Linienzug, Punkte. Untere 3 Bit = Eckpunktformat, dann 16 Bit Anzahl |

**Der Strom trägt keine Längenangabe.** Ist die berechnete Größe eines Eckpunkts falsch, wird alles dahinter als Müll gelesen, und der Fehler zeigt sich weit weg von der Ursache. Die Größe folgt aus VCD (was ist da: direkt, 8-Bit- oder 16-Bit-Index) und VAT (welches Format).
Bei uns überschrieb die Laufzeit das Normalenformat vor dem Zeichnen: 56 statt 32 Byte je Eckpunkt, Absturz im ersten Level. [G]

Prüfung, die sofort hilft: Eckpunktgröße × Anzahl gegen die wirklich geschriebenen Bytes vergleichen und bei Abweichung VCD und VAT ausgeben.

## Texturen [A]

Alle Formate liegen in Kacheln, big-endian:

| Nr. | Format | Kachel | Bytes je Kachel |
|---|---|---|---|
| 0 | I4 | 8×8 | 32 |
| 1, 2 | I8, IA4 | 8×4 | 32 |
| 3, 4, 5 | IA8, RGB565, RGB5A3 | 4×4 | 32 |
| 6 | RGBA8 | 4×4 | 64 (erst AR, dann GB) |
| 8, 9, A | C4, C8, C14X2 (Palette) | 8×8, 8×4, 4×4 | 32 |
| E | CMPR (ähnlich DXT1) | 8×8 aus vier 4×4-Blöcken | 32 |

RGB5A3: oberstes Bit 1 = RGB555 deckend, 0 = RGB444 mit 3 Bit Alpha.

**Cache-Regel:** Das Spiel darf Bilddaten an derselben Adresse ändern und meldet das mit `GXInvalidateTexAll`. Der Texturcache des Ports muss danach auch schon **gebundene** Texturen neu prüfen. Sonst stehen Videos still. [G]

## EFB und Kopien [A]

- Gezeichnet wird in den EFB (640×528). `GXCopyDisp` kopiert ihn in den Bildpuffer im Hauptspeicher, `GXCopyTex` in eine Textur (Schatten, Unschärfe, Nachbearbeitung).
- EFB-Kopien auf der GPU halten, nicht in den Hauptspeicher zurücklesen, außer das Spiel liest sie mit der CPU.
- `GXCopyDisp` kann zugleich löschen. Ohne diesen Schritt schmiert das Bild.
- PAL-Bilder haben andere Höhen als NTSC. Schwarze Streifen können vom Spiel gewollt sein: erst mit einer Referenz vergleichen.

## Ebene für den Port wählen

- GX-Funktionen durch eigene ersetzen (bei uns Aurora mit WebGPU/Vulkan) ist einfacher als ein FIFO-Emulator, der Strom muss trotzdem verstanden werden, weil Display-Listen fertig auf der Disc liegen.
- Nicht ersetzte Hilfsfunktionen wie `GXGetCullMode` lesen SDK-interne Daten, die dann niemand pflegt. Nach allen Lesern suchen. [G]
- Tiefe: GX nutzt 24 Bit und einen Bereich von −w bis 0, Vulkan 0 bis w. Projektion umrechnen.
- Shader entstehen aus dem TEV-Zustand. Zustände sammeln und vorab übersetzen, sonst ruckelt es beim ersten Auftauchen.
