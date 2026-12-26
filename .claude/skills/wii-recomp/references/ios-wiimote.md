# IOS, Geräte und Wiimote

## IOS in Kürze [W]

IOS läuft auf dem ARM-Prozessor Starlet, getrennt vom Spiel. Es verwaltet Disc, NAND, USB, Bluetooth, Netz und Rechte.
Jede IOS-Nummer ist ein eigener Titel (1-N). Ein Spiel verlangt in seinen Titeldaten eine bestimmte Nummer.
IOS selbst muss man für einen Port **nicht** nachbauen: Es reicht, die Anfragen zu beantworten, die das Spiel stellt.

## IPC: so redet das Spiel mit IOS [W]

Register: 0D000000 PPCMSG (Zeiger auf Anfrage), +4 PPCCTRL, +8 ARMMSG (Antwort), +C ARMCTRL. Auf der ARM-Seite liegen sie bei 0D800000.

Anfrageblock: 0x40 Byte, auf 0x20 ausgerichtet.

| Versatz | Feld |
|---|---|
| 00 | Befehl: 1 open, 2 close, 3 read, 4 write, 5 seek, 6 ioctl, 7 ioctlv, 8 Antwort |
| 04 | Ergebnis, negativ = Fehler |
| 08 | Dateinummer (fd) |
| 0C bis 1C | fünf Argumente |

- open: Pfad, Modus (1 lesen, 2 schreiben, 3 beides). read/write: Adresse, Länge. seek: Versatz, Ausgangspunkt (0 Anfang, 1 aktuell, 2 Ende).
- ioctl: Nummer, Eingabeadresse und -länge, Ausgabeadresse und -länge.
- ioctlv: Nummer, Anzahl Eingaben, Anzahl Ausgaben, Zeiger auf Liste aus (Adresse, Länge), erst Eingaben, dann Ausgaben.
- Puffer sollen auf 32 Byte ausgerichtet sein, Zeiger im Block sind physisch. [A]
- Im Port auf Höhe von `IOS_Open`, `IOS_Ioctl`, `IOS_IoctlvAsync` und so weiter ersetzen, nicht auf Registerebene. Die Async-Fassungen müssen ihren Rückruf **später** aufrufen, nicht schon im Aufruf. [A]

## Geräte [W]

| Pfad | Zweck |
|---|---|
| `/dev/di` | Disc. ioctl 70 Kennung lesen, 71 lesen (Länge, Versatz/4), 8B Partition öffnen, 8A Reset, E0 Fehlercode |
| `/dev/fs` | NAND. 3 Ordner, 4 Liste, 5/6 Rechte, 7 löschen, 8 umbenennen, 9 anlegen, B Größe, C Belegung |
| `/dev/es` | Titel und Rechte, nur ioctlv. 1B Ticketansicht der Disc, 1D Datenordner, 20 Titelkennung |
| `/dev/usb/oh1/57e/305` | das Bluetooth-Modul, darüber laufen die Wiimotes [G] |
| `/dev/stm/immediate`, `/dev/stm/eventhook` | Ausschalten, Neustart, Tasten am Gerät |
| `/dev/net/…` | Netz, SSL, WiiConnect24 |
| `/dev/sha`, `/dev/aes` | Prüfsummen, Verschlüsselung |
| `/dev/sdio/slot0` | SD-Karte |

Die Nummern sind hexadezimal. 1D ist [A].

Fehlercodes: -4 ungültig, -101 falsches Argument, -102 kein Zugriff, -105 gibt es schon, -106 gibt es nicht, -107/-108 voll, -115 Ordner nicht leer, -118 belegt.
**-106 ist beim ersten Start normal**: Der Spielstand fehlt dann einfach. Wer hier Erfolg meldet, bringt das Spiel durcheinander.

## NAND im Port

- Spielstände liegen unter `/title/00010000/<Kennung als Hex>/data`. [A] Auf einen normalen Ordner abbilden.
- `NAND…Async`-Funktionen haben fast gleiche Formen. Bei uns war `NANDMoveAsync` als `NANDGetLength` zugeordnet, Speichern wurde dadurch nie fertig. [G]
- Spiele schreiben oft erst nach `/tmp` und verschieben dann. Verschieben und Löschen müssen stimmen, nicht nur Schreiben. [A]

## Wiimote [W]

Bluetooth-HID. Berichte an die Fernbedienung (Ausgang):

| Bericht | Zweck |
|---|---|
| 10 | Rumble. Bit 0 im ersten Byte steuert Rumble auch in **allen** anderen Ausgangsberichten |
| 11 | LEDs |
| 12 | Berichtsart wählen, Bit 2 = ständig senden |
| 13, 1A | Kamera an |
| 14, 18, 19 | Lautsprecher an, Daten, stumm |
| 15 | Status anfordern |
| 16, 17 | Speicher oder Register schreiben, lesen |

Berichte vom Gerät (Eingang), mit Nutzlänge:

| Bericht | Inhalt |
|---|---|
| 20 (6) | Status: Batterie, LEDs, Erweiterung ja/nein |
| 21 (21) | gelesene Daten, höchstens 16 Byte je Bericht |
| 22 (4) | Bestätigung |
| 30 (2) | Tasten |
| 31 (5) | Tasten + Beschleunigung |
| 32 (10), 34 (21) | Tasten + 8 oder 19 Byte Erweiterung |
| 33 (17) | Tasten + Beschleunigung + 12 Byte Kamera |
| 35 (21) | Tasten + Beschleunigung + 16 Byte Erweiterung |
| 36, 37 (21) | mit 10 Byte Kamera und 9 oder 6 Byte Erweiterung |
| 3D (21) | nur Erweiterung |
| 3E, 3F | geteilter Bericht mit voller Kamera |

Tasten (gedrückt = 1). Mit unserer virtuellen Fernbedienung geprüft [G]. Byte 1: 01 links, 02 rechts, 04 unten, 08 oben, 10 Plus. Byte 2: 01 Zwei, 02 Eins, 04 B, 08 A, 10 Minus, 80 Home.

Beschleunigung: Nullpunkt etwa 0x80 (8 Bit) oder 0x200 (10 Bit). 1 g sind etwa 0x1A mehr in 8 Bit, also 0x68 in 10 Bit; beim Nunchuk 0x33 in 8 Bit. Mit diesen Werten nimmt das Spiel unsere virtuelle Fernbedienung an [G]. Kalibrierung liegt im EEPROM ab 0016, Prüfsumme = Summe + 0x55.

Erweiterung: Register A400F0 = 55, danach A400FB = 00 schaltet die Verschlüsselung ab. Kennung ab A400FA (Nunchuk: 00 00 A4 20 00 00 [G]), Daten ab A40008.

Nunchuk, 6 Byte: Stick X, Stick Y, Beschleunigung X, Y, Z (obere 8 Bit), dann ein Byte mit den unteren Bits: 7-6 Z, 5-4 Y, 3-2 X, Bit 1 = C, Bit 0 = Z-Taste [G].
**Beim Nunchuk heißt 0 gedrückt.** Stick etwa 35 bis 228, Mitte 128.

Für Schwünge verlangen Spiele meist einen kurzen Verlauf über mehrere Berichte, kein einzelnes Maximum. Eine virtuelle Fernbedienung auf Protokollebene (Berichte erzeugen) hat sich bewährt, weil das ganze SDK dahinter unverändert bleibt. [G]
