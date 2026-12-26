# Dateien, Module und Symbole

Alles big-endian.

## DOL (`sys/main.dol`) [G]

| Versatz | Inhalt |
|---|---|
| 00 | 7 Dateiversätze Code, dann 11 Daten |
| 48 | 7 Adressen Code, dann 11 Daten |
| 90 | 7 Größen Code, dann 11 Daten |
| D8, DC | BSS-Adresse, BSS-Größe |
| E0 | Einsprung |

BSS überdeckt oft `.sdata` und `.sbss`: beim Nullen nur wirklich freie Bereiche löschen. [A]

## REL und RSO

Beides sind nachladbare Module mit Relokationen. **REL** verweist über Modulnummer, Sektion und Versatz. **RSO** bindet über Namen und bringt eine Exportliste mit, ein Glücksfall für Symbole. [A]

RSO-Kopf als 32-Bit-Worte [G]: next, prev, Sektionszahl, Sektionstabelle, Namensversatz, Namenslänge, Version, BSS-Größe, vier Bytes (Sektionen von prolog, epilog, unresolved, bss), prolog, epilog, unresolved, dann je Versatz und Größe von: interne Relokationen, externe Relokationen, Exporte, Exportnamen (nur Versatz), Importe, Importnamen (nur Versatz).
- Relokation: 12 Byte (Versatz, Info, Zusatz). Info: unterstes Byte = Art, Rest = Symbol oder Sektion.
- Export: 16 Byte (Name, Versatz, Sektion, Prüfwert). Import: 12 Byte.
- Bit 0 im Sektionsversatz heißt ausführbar.

Arten: 1 ADDR32, 4 ADDR16_LO, 5 ADDR16_HI, 6 ADDR16_HA, 10 REL24, 11 REL14.

**Vorabbindung** für statische Übersetzung: Ladeadresse und BSS über mehrere Starts messen. Sind sie gleich, Modul fest an diese Adresse übersetzen und beim Laden vergleichen, bei Abweichung abbrechen. Achtung: Ein anderes Ladetempo kann die Reihenfolge der Speicheranforderungen und damit die Adresse ändern. [G]
Nicht auflösbare Importe zeigen beim SDK-Lader auf `_unresolved`. Genauso machen und melden.

## Weitere Formate [A]

U8-Archiv (`.arc`, Kennzahl 55AA382D), Yaz0 (gepackt), TPL (Texturen), BRRES, BRSTM/BRSAR (Ton), THP (Video: JPEG-Bilder und ADPCM).

## Symbole finden

1. **decomp-toolkit** (`dtk dol split`) liefert Funktionsgrenzen, Sektionen und viele SDK-Namen. Namen `fn_…` sind geraten, die Grenzen meist gut.
2. Exportlisten der RSO-Module, `.sel`-Dateien, vergessene `.map`-Dateien auf der Disc.
3. C++-Laufzeittypdaten (RTTI): Klassennamen stehen im Klartext, daneben die Methodentabellen. [A]
4. Texte von `OSReport` und Assertions mit Dateinamen.
5. Tabellen aus Zahl, Zeiger, Namenszeiger. So fanden wir die komplette Levelliste samt Erbauern und daraus den Levelsprung. [G]

CodeWarrior-Namen: `update__6PlayerFf` heißt `Player::update(float)`. Zahl = Länge des Klassennamens, F = Argumente. [A]

## SDK-Funktionen aus einem anderen Spiel zuordnen [G]

Spiele mit ähnlichem SDK-Stand haben die Funktionen meist in gleicher Reihenfolge und Größe. Verfahren: gleiche Namen und lange gleiche Größenfolgen als Anker, Lücken nach Größe ausrichten. Danach eine **Gegenprobe**: einen Teil der bekannten Namen verstecken und zählen, wie viele richtig gefunden werden (bei uns 215 richtig, 1 falsch, 36 offen).

Trotzdem waren einzelne Zuordnungen falsch, und jede davon wurde ein schwer erkennbarer Fehler. Darum vor dem Ersetzen prüfen:
- Greift die Funktion auf die erwarteten Register oder Daten zu?
- Passen Argumentzahl und Aufrufer?
- Gibt es eine zweite, fast gleiche Funktion (mit und ohne `Async`, mit und ohne Unterstriche)?
