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
| 28.12.2026 | Zwischenbilder sind Standard ("Wie der Bildschirm"), neuer Schlüssel `[video] picture_fps`; `frame_interpolation_fps` wird nicht mehr gelesen | Vorgabe der Spezifikation, Abschnitt 4. Der alte Weg war für 60-Hz-Spiele gebaut und verwarf bei MadWorld (30 Bilder) jedes Zwischenbild | gilt |
| 28.12.2026 | Windows-Fassung, Zwischenbilder für 30 Bilder und Paketwerkzeuge aus dem Nachbarprojekt ZackWickiRecomp (gleicher Nutzer, gleiche Basis, GPL-3.0) übernommen und angepasst | dort schon geprüft, spart eine zweite Entwicklung | gilt |
| 28.12.2026 | Mods sind Ordner oder ZIP in `mods/`, der oberste gewinnt. ZIPs werden nach `mods/.unpacked` entpackt | ein Weg für beides, Aurora und der Dateiaustausch brauchen echte Dateien | gilt |
| 28.12.2026 | Fertige Pakete bauen das Spiel beim ersten Start aus der Disc des Spielers, Compiler liegt bei | Pakete dürfen keinen Spielcode enthalten | gilt |
| 28.12.2026 | Windows-Paket ohne `dxcompiler.dll` und `dxil.dll`; die Visual-C++-Laufzeit liegt nicht bei, das Startfenster prüft sie und öffnet Microsofts Seite | Weitergabe nicht oder nur unter Bedingungen erlaubt | gilt |
| 28.12.2026 | Pakete ohne `nodtool`: Es enthält die öffentlich bekannten Wii-Schlüssel. Spieler entpacken ihre Disc vorher (Dolphin) und wählen den Ordner, NKit geht direkt | Vorschlag des Nutzers, damit nichts Heikles im Release steckt | ersetzt |
| 28.12.2026 | Pakete mit `nodtool`, aber ohne Wii-Schlüssel. RVZ, WIA, NKit und entpackte Ordner gehen ohne; für ISO, WBFS, CISO, GCZ und NFS legt der Spieler seine Schlüsseldatei neben die Disc oder das Programm. Die Einrichtung setzt den Schlüssel in eine Kopie ein und löscht sie danach | Wunsch des Nutzers, Lösung aus Zack & Wiki übernommen | gilt |
| 28.12.2026 | Bei einer Weitergabe gehört `MadWorld-Quellen.tar.xz` neben die Pakete (`tools/paket/quellen.sh`) | GPL-3.0 | gilt |
| 28.12.2026 | Ordner beim ersten Start wählbar: üblicher Ordner ist vormarkiert, sonst eigener Unterordner `MadWorldRecomp`. Die Wahl steht in `platz.txt` im üblichen Ordner. Fehlt der gemerkte Ordner, wartet das Fenster, statt neu einzurichten; `MADWORLD_ORDNER` geht vor und fragt nicht | Wunsch des Nutzers, Vorlage aus Zack & Wiki; wichtig für SD-Karten | gilt |
| 28.12.2026 | Cheats stehen auf der Seite SPIELHILFEN (zuerst MODS), sind bei jedem Start aus und werden nicht gespeichert. Bosse sind vom Cheat "erster Treffer" ausgenommen, das Zeitlimit hat keinen Cheat | Wunsch des Nutzers; Bosskämpfe hängen am Leben des Bosses, an der Uhr des Raums vermutlich mehr als nur das Limit | gilt |
| 28.12.2026 | Das Menü öffnet mit F10 und F1, am Gamepad mit beiden Sticks oder Select+Start | Vorgabe nennt F1 oder Minus+Plus; F10 war schon überall beschriftet | gilt |
| 28.12.2026 | "Unbegrenzt" heißt im Menü 360 FPS (mehr geht nicht) | Aurora legt höchstens so viele Zwischenbilder an | gilt |
| 28.12.2026 | Kein FXAA, keine anisotrope Filterung, kein MSAA, kein eigener Bicubic-Filter | FXAA matschig, anisotrop 16x ohne sichtbaren Unterschied (beides nur im ersten Level angesehen), MSAA stürzte ab (Bicubic nicht ausprobiert, FSR 1 deckt das Hochskalieren ab); Nutzer am 27.12.2026: Bildverbesserer ohne Nutzen weglassen | gilt |
| 28.12.2026 | Kein zweiter Weg über schnellere Spiellogik | laut Vorgabe nur, wenn Havok, KI und Zeitfenster nachweislich stimmen; das ist nicht nachgewiesen | Streichung noch vom Nutzer zu bestätigen |
| 28.12.2026 | Das Repo wird mit 0.1.3 öffentlich | Wunsch des Nutzers; vorher Verlauf auf private Daten, Schlüssel und Spieldaten geprüft | gilt |
| 28.12.2026 | Keine Fassung für macOS, gilt für alle Stellen in der Vorgabe | Entscheidung des Nutzers | gilt |
| 28.12.2026 | Keine Bilder aus dem Spiel im Repo und auf der Projektseite | Wunsch des Nutzers, damit es keine Probleme gibt | gilt |
| 28.12.2026 | Schrift und Anzeigen im HD-Bild bekommen eine eigene Größengrenze und eigenen Speicher, aber keinen eigenen Filter | härterer Filter für Schrift ausprobiert: neben echten 4x kaum sichtbar, Strahlen und Verläufe wurden gröber | gilt |
