# STATUS

**Meilenstein M0:** Untersuchung fertig, wartet auf Freigabe. Noch kein unabhängiger Prüfer eingesetzt.

## Geprüft (selbst ausgeführt)
- Disc: RZZP8P Rev 0, vollständig ausgelesen mit dtk 1.9.1 (selbst gebaut) nach `work/disc`
- Wiicompiled `c097908`: Übersetzer baut unter Linux (0 Warnungen)
- `main.dol` unverändert: Abbruch, `State-free ABI at 0x801126D4 retained CpuContext access`, mit und ohne Funktionsliste
- `main.dol` mit `patches/wiicompiled-m0-disable-state-free.patch` und `RECOMP_DISABLE_STATE_FREE=1`:
  22.879 Funktionen, 0 nicht unterstützte Befehle, 9,3 s
- Stichprobe jeder 60. Funktion: 381 von 381 kompilieren mit Clang 22
- Übersetzer-Tests: 1412 von 1413 bestanden. Der Fehlschlag stammt vom M0-Testschalter (Test verbietet
  direkte Umgebungsvariablen), nicht von Upstream
- wii-recomp `b4ffa87`: übersetzt `main.dol` (17 unbekannte Befehle) und RSO (5.315 Funktionen)
- RSO-Importe und Relokationen: `tools/rso_report.py`
- Symbolvergleich USA/Europa: 22.824 von 22.830 Funktionen gleich groß
- Nur ein Aufruf der Bildraten-Funktion, mit Intervall 2 (Disassembly)
- Middleware laut Texten in `main.dol`: Havok 5.0.0-b1, THP-Videos

## Vermutet
- EU-Logik läuft mit 25 Schritten pro Sekunde (aus Code und Videotabelle gelesen, nicht gemessen)
- Pointer wird nicht gebraucht (Aussage von MadWorldDecomp, nicht nachgeprüft)
- RSO-Weg funktioniert zur Laufzeit (madworldsource berichtet das für die US-Version)

## Offen
- Ausgabe von wii-recomp nicht kompiliert und nicht gestartet, Paper-Mario-Fork des Übersetzers nicht getestet
- Nichts vom Spiel wurde bisher gestartet
- Audio: `.rsd`/`.rsp` sind ohne lesbaren Kopf; Archive: `DAT`, `CPK` (Inhalt verschleiert). Aufbau ungeklärt
- Seitenverhältnis, selbstmodifizierender Code, Fernbedienungs-Lautsprecher
- Wiicompiled-Runtime unter Linux noch nicht gebaut
