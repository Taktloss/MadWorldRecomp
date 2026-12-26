# MadWorld Recomp

Native PC-Version von MadWorld (Wii, PAL `RZZP8P` Rev 0) per statischer Rekompilierung.
Auftrag: `MadWorld-Recomp-Prompt.md`. Stand: `STATUS.md`. Reihenfolge: `PLAN.md`.

## Regeln
- Nichts behaupten, was nicht geprüft ist. "Kompiliert" heißt nicht "läuft".
- Nie ins Repo: Disc, extrahierte Dateien, Texturen, Schlüssel, übersetzter Spielcode.
  `tools/check_repo.py` prüft das vor jedem Commit (`--install` richtet den Hook ein).
- Übersetzten Code nie von Hand ändern. Übersetzer, Konfiguration oder Hooks anpassen.
- Jeder Stub loggt sich und steht in `STUBS.md`.
- Nach drei erfolglosen Versuchen stoppen und Befunde aufschreiben.
- Code ohne klare Lizenz nicht kopieren. Fremdes in `THIRD_PARTY.md` eintragen.
- Der nächste Meilenstein beginnt erst nach Abnahme durch den Prüfer (`.claude/agents/pruefer.md`).

## Aufbau
- `engine/wiicompiled/`: übernommener Übersetzer (C#) und Laufzeit (C++20), mit eigenen Änderungen
- `projects/rzzp8p/recomp.yml`: Eingaben, Adressen und Modulbindung für die PAL-Disc
- `tools/`: eigene Werkzeuge
- `ref/`, `work/`: nur lokal (fremde Repos, Disc-Inhalt, Ausgaben)

## Befehle
```bash
cd engine/wiicompiled/translator && dotnet build Translator.sln -c Release
dotnet test tests/Translator.Tests/Translator.Tests.csproj -c Release --no-build
python3 tools/make_function_map.py work/dtk/symbols.txt work/disc/sys/main.dol projects/rzzp8p/keine_funktionen.txt work/rzzp8p/MAP.txt
dotnet engine/wiicompiled/translator/src/Translator.Cli/bin/Release/net8.0/Translator.Cli.dll \
  translate-recursive 0x800062F0 --project projects/rzzp8p/recomp.yml
python3 tools/compile_translated.py work/rzzp8p 10 work/disc/files/dll/Rel/enemyRSO.rso 0x81200000   # alles, etwa 3 Minuten
python3 tools/check_wide_paired.py work/disc/sys/main.dol work/rzzp8p/MAP.txt \
  work/disc/files/dll/Rel/enemyRSO.rso 0x81200000 work/rzzp8p/generated/functions
python3 -m unittest discover tools/tests             # Gegentests der Werkzeuge
python3 tools/cputest/run.py work/cputest            # CPU-Vergleich mit Dolphin und qemu, etwa 15 s
tools/configure_runtime.sh && ninja -C work/build-runtime -j12 mkw_runtime   # Laufzeit ohne Spielcode
python3 tools/match_sdk.py work/dtk/symbols.txt projects/rzzp8p/sdk_map.txt   # Ersatzfunktionen zuordnen
```
