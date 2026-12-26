# Fehlerfälle aus der Praxis

Alles hier ist im Projekt wirklich passiert und behoben [G], die Suchtabelle am Ende fasst es zusammen.

| Was man sah | Ursache | Lösung |
|---|---|---|
| Spiel 1,6-mal zu schnell, FPS-Anzeige sah gut aus | Clang entfernte die Leseschleife, die auf zwei Wecker wartet | Schleife durch echtes Warten ersetzt. Suche: `find_spin_loops.py` |
| Knopfdruck greift statt zu schlagen | Folge des falschen Tempos: das Zeitfenster war zu kurz | Tempo behoben, nicht die Eingabe |
| Figur versinkt im Boden | f1 kam als gepacktes Paar aus einem Aufruf über Zeiger | Übersetzer wandelt f1 vor jeder Rückkehr |
| Absturz beim Zeichnen im Level | falsche Eckpunktgröße, Strom verschoben | Normalenformat nicht mehr überschreiben |
| Videos stehen still, Ton läuft weiter | Texturcache ignorierte `GXInvalidateTexAll` bei gebundenen Texturen | Cache prüft neu |
| Untertitel zeigen falsche Zeichen | Ladebildschirm gab eine Schrift frei, die schon jemand anderem gehörte. Auf der Wii lädt die Disc so langsam, dass es nie auffällt | nur die eigene Schrift freigeben |
| Speichern wird nie fertig | `NANDMoveAsync` war als `NANDGetLength` zugeordnet | Zuordnung berichtigt |
| Bild steht, FPS gut | Interrupts kamen nicht an, Pad-Abfrage wartete ewig | beim Freigeben der Interrupts zustellen |
| Abbruch am Ende einer Aufgabe | Spiel beendet Aufgaben mit einer C++-Ausnahme | Fänger gezielt nachgebaut |
| Aufruf über Zeiger findet keine Funktion | Funktionen aus einem einzigen `blr` fehlten in der Liste | Codezeiger in den Daten mit auswerten |
| Rechenergebnis um 1 Einheit daneben | Double zu früh auf Single gerundet | volle Genauigkeit in ps0 behalten |
| NaN aus `fres` | Compiler ersetzte Bitvergleich durch Gleitkommavergleich | `-fdenormal-fp-math=dynamic` |
| Modul liegt an anderer Adresse | anderes Lesetempo ab Programmstart | Adresse beim Laden prüfen, Tempo nicht nebenbei ändern |

## Suchwege

**Es hängt.** Speicherabbild ziehen, `guest_threads.py` laufen lassen. Welcher Thread wartet, in welcher Funktion, und wer müsste ihn wecken? Dort fehlt meist ein Rückruf oder Interrupt.

**Es stürzt ab.** Zuerst die Aufrufkette mit Spieladressen, dann rückwärts: Woher kommt der falsche Wert? Nullzeiger im Spiel sind oft die Folge eines Stubs, der Erfolg meldet und nichts ausfüllt.

**Es sieht falsch aus.** Zustand an der Stelle lesen, wo er entsteht (Position, Matrix, Animationswert), nicht am Bild raten. Mit Dolphin am gleichen Punkt vergleichen.

**Es ist nur manchmal kaputt.** Ladetempo, Reihenfolge der Threads und nicht gesetzter Speicher sind die üblichen Verdächtigen. Mit echtem Disc-Tempo (etwa 8 MB/s) gegenprüfen.

**Es rechnet falsch.** Einzelne Funktion mit gleichen Eingaben in Dolphin und im Port laufen lassen und Register vergleichen.

## Testen ohne Handarbeit

- Eingaben nach Zeitplan einspeisen und zu festen Zeitpunkten Bilder machen, in einem unsichtbaren Fenster (zum Beispiel gamescope ohne Anzeige), stumm.
- Jeder Testlauf bekommt einen frischen eigenen Speicherstand, nie den des Nutzers.
- Vorspulen über eine schnellere Uhr. Vorher messen, bis zu welchem Faktor keine Spielschritte verloren gehen (bei uns 4-fach ja, 6-fach nein).
- Feste Zeitpläne laufen auseinander, sobald gekämpft wird. Besser liest das Testprogramm Positionen aus dem Spielspeicher.
- Levelsprung über den Raumwechsel des Spiels selbst, nur im normalen Spielzustand auslösen. Spart bei jedem Test Minuten.
- Ein geladenes Level ist nicht durchgespielt. Beides getrennt aufschreiben.

## Quellen

- wiibrew.org: Hardware, Memory map, IOS, Geräte, Wiimote
- Handbücher: „IBM Broadway/Gekko User's Manual“, „PowerPC Programming Environments Manual“
- Dolphin (GPL): genaueste freie Nachbildung, vor dem Kopieren die Lizenz beachten
- decomp-toolkit, Aurora (nachgebautes GX), Wiicompiled, dazu Decompilation-Projekte mit SDK-Namen. Lizenz jedes Projekts prüfen: Ohne Lizenz nur lesen, nichts übernehmen
