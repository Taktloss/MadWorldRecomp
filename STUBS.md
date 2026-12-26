# Stubs und bewusste Lücken

Jeder Stub meldet sich zur Laufzeit. Die Stubs der Laufzeit sind per Textsuche nach "stub" in `runtime/src` erfasst;
Lücken, die dort anders heißen, können fehlen.

| Stelle | Was fehlt | Meldung | Betrifft das Spiel |
|---|---|---|---|
| `runtime/src/fpu_helpers.cpp`, `ApplyFpscr` | FPSCR[RN]: gerechnet wird immer mit Rundung zur nächsten Zahl | `[stub] FPSCR[RN]=… requested` (je Art einmal) | nur Debugger- und Systemroutinen schreiben FPSCR ganz (Maschinencode gelesen) |
| Import `jkRigEvent__7cEm0480F…` im RSO | keine Definition auf der Disc; gebunden an `_unresolved` wie beim SDK-Lader | Übersetzer meldet es beim Binden; `_unresolved` im Spiel noch nicht erprobt | nur über Eintrag `+0x74` der Methodentabelle von `cEm0480`; ob er aufgerufen wird, zeigt erst die Laufzeit |
| `bso`/`bns` | der Übersetzer lehnt die Funktion ab | Meldung beim Übersetzen | nein, kommt nicht vor |

## Stubs der übernommenen Laufzeit

Aus dem Quelltext gelesen. Welche davon MadWorld aufruft, zeigt erst der Start.

| Stelle in `runtime/src/hle` | Was fehlt | Meldung |
|---|---|---|
| `vi.cpp`, `VIInit_caseD_0/1/2` | Registerzugriffe der Bildausgabe | `… stubbed` |
| `sc.cpp`, `OSIsTitleInstalled`, `OS__CheckInstall` | echte Prüfung; melden immer Erfolg | `CINS: …`, `… (stubbed)` |
| `os/os_init.cpp`, `SIInit`, `SISetSamplingRate` | GameCube-Anschlüsse | `… called` |
| `os/os_init.cpp`, `OS____InitMemoryProtection`, `OS____PSInit`, `__init_hardware`, `PPCMtdec` | Speicherschutz, Prozessor- und Zeitgeberregister | `… called (stubbed)` |
| `os/os_interrupt.cpp`, `EXI*` | EXI-Bus; meldet Erfolg | `… (stubbed success)` |
| `os/os_interrupt.cpp`, IPC-Register | direkter Zugriff auf die IOS-Schnittstelle | `IPC hardware access detected …` |
| `gx/gx_fatal_stubs.cpp` | GX-Funktionen, die hier nie laufen dürften | bricht mit Meldung ab |
| `storage/dvd.cpp`, `DVDLowStopMotor`, `…RequestError`, `…Reset`, `…AudioBufferConfig`, `…SetMaximumRotation`, `…Prepare{Cover,Status}Register` | kein echtes Laufwerk; melden Erfolg | `DVDLow… (stubbed)` |
| SDK-Funktion `8030FEF4`, `DVDLowPrepareControlRegister` | nicht ersetzt, bräuchte den Befehlspuffer aus `DVDLowInit`; kommt nur bei der Fehlermeldung nach einem Lesefehler dran | `NULL pointer dereference` |
| `os/os_thread.cpp`, `ExceptionTransferControl_MadWorld` | führt nur den Fänger am Aufgabenende (`8021F310`) aus, jeder andere bricht ab | `[exception] the game caught a C++ exception` |
| `audio/audio.cpp`, `AISetDSPSampleRate` | 48 kHz: Ausgabe bleibt bei 32 kHz | `AISetDSPSampleRate(48 kHz) (stubbed)` |
| Adressen ohne Gegenstück in MadWorld | Variablen, die nur Mario Kart Wii hat | `[region] MadWorld has no known counterpart …` (je Adresse einmal) |
