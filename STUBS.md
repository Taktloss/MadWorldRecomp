# Stubs und bewusste Lücken

Jeder Stub meldet sich zur Laufzeit. Die Laufzeit von Wiicompiled ist noch nicht gebaut; ihre eigenen Stubs werden in M2
erfasst. Diese Liste ist deshalb noch nicht vollständig.

| Stelle | Was fehlt | Meldung | Betrifft das Spiel |
|---|---|---|---|
| `runtime/src/fpu_helpers.cpp`, `ApplyFpscr` | FPSCR[RN]: gerechnet wird immer mit Rundung zur nächsten Zahl | `[stub] FPSCR[RN]=… requested` (je Art einmal) | nur Debugger- und Systemroutinen schreiben FPSCR ganz (Maschinencode gelesen) |
| Import `jkRigEvent__7cEm0480F…` im RSO | keine Definition auf der Disc; gebunden an `_unresolved` wie beim SDK-Lader | Übersetzer meldet es beim Binden; `_unresolved` im Spiel noch nicht erprobt | offen, siehe `PLAN.md` Abschnitt 3 |
| `bso`/`bns` | der Übersetzer lehnt die Funktion ab | Meldung beim Übersetzen | nein, kommt nicht vor |
