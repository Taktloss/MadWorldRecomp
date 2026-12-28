# Fremde Quellen

`engine/wiicompiled/` ist eine Kopie von Wiicompiled `c097908` (GPL-3.0) mit eigenen Änderungen. Dessen eigene
Lizenztexte und Hinweise liegen dort. Das Untermodul `aurora-main`
(patchzyy/aurora-wiicompiled, `224f70b`, MIT) liegt nur lokal in `ref/aurora-wiicompiled`. Eigene Änderungen daran stehen
in `patches/aurora/` (enthalten kurze Aurora-Ausschnitte, MIT). Dessen Bau lädt nach `work/deps`:
Dawn v20260807.225922 (Binärpaket von encounter), SDL 3.4.10, Dear ImGui 1.91.9b, Abseil 20240722.0, xxHash 0.8.4,
fmt 12.1.0, zlib-ng 2.3.3, libpng 1.6.58, FreeType 2.14.3, SQLite 3.51.3, zstd 1.5.7, Tracy 0.14.1, mbedTLS 3.6.7.
Bildfilter in `runtime/src/present_filter.cpp`: SMAA 1x (Jimenez u. a., MIT) nach WGSL übertragen, die beiden Tabellen unverändert in
`runtime/third_party/smaa`, Lizenztext in `engine/wiicompiled/licenses/SMAA.txt`. FSR 1 (AMD, EASU und RCAS, MIT) ohne Vorlage
neu in WGSL geschrieben, Lizenztext in `engine/wiicompiled/licenses/FSR1.txt`.

Schrift im Setup-Menü: Roboto 3.009 (The Roboto Project Authors, OFL-1.1), auf lateinische Zeichen verkleinert in
`runtime/src/setup_menu_fonts.inc`, Lizenztext in `engine/wiicompiled/licenses/Roboto-OFL.txt`.

Lizenztexte der eingebauten Bibliotheken: `engine/wiicompiled/licenses/`, unverändert aus den Quellpaketen kopiert (Dawn: aus dem Kopf von `DawnNative.h`,
das Binärpaket enthält keine eigene Datei). libco, pugixml, toml11 und Crypto++ haben ihre bei sich in `runtime/third_party/`. SQLite ist gemeinfrei.
Bei doppelter Lizenz gilt: FreeType nach FTL, Zstandard nach BSD-3-Clause, Mbed TLS nach Apache-2.0, hidapi in SDL nach BSD.
Im fertigen Dawn-Paket stecken außer Dawn und Tint (BSD-3-Clause) nur SPIRV-Tools und Abseil (beide Apache-2.0) und Kopfdateien von Khronos (MIT oder Apache-2.0), festgestellt am 28.12.2026 an allen Symbolen der Linux-Bibliothek; die Windows-DLL nur an ihren Texten geprüft.
Die drei Testdateien `RetroWfcPayload/binary/*.bin` und die Dateien unter `runtime/assets/wii/` stammen unverändert aus dem öffentlichen Repo der Vorlage (`c097908`). In die Pakete kommen die Testdateien nicht.
Die Lizenztexte aller Teile sammelt `tools/paket/lizenzen.py` in den Ordner `lizenzen` jedes Pakets.
Die Visual-C++-Laufzeit von Microsoft liegt nicht bei, das Startfenster meldet, wenn sie fehlt.
Zwischenbilder für 30-Bilder-Spiele, Windows-Bau und `tools/paket/` stammen aus dem Nachbarprojekt ZackWickiRecomp (gleicher Autor, GPL-3.0).
Das Programmsymbol (`tools/paket/symbol.svg`) ist selbst gezeichnet.
`ref/` liegt nur lokal und ist in `.gitignore`.

| Projekt | Commit | Lizenz | Nutzung |
|---|---|---|---|
| patchzyy/Wiicompiled | `c097908` | GPL-3.0 | Basis, in `engine/wiicompiled/` |
| Zontex/wii-recomp | `b4ffa87` | GPL-3.0 | RSO-Wissen, Plan B |
| JaredMoss1996/MadWorldDecomp | `6e02a76` | CC0 | US-Symbole, Notizen |
| josiahg2502-glitch/NewSuperPaperBros | siehe `ref/` | GPL-3.0 (`wiicompiled/LICENSE`) | Vorbild Modulbindung, HD-Texturen |
| peiikai/LASRecomp | `f637469` | MIT | Vorbild Menü |
| encounter/decomp-toolkit | `3eb7314` | MIT/Apache-2.0 | Werkzeug |
| matteo101man/madworldsource | siehe `ref/` | **keine** | nur gelesen, nichts übernehmen |
| encounter/nod | `ebd80ca`, Windows: `v2.0.0-alpha.12` | MIT/Apache-2.0 | `nodtool` liest die Standardformate, liegt den Paketen ohne die Wii-Schlüssel bei (`tools/paket/schluessel.py`) |
| mstorsjo/llvm-mingw | `20260616`, Pakete: `20261006` (LLVM 23.1.3) | Apache-2.0 mit LLVM-Ausnahme, mingw-w64: ZPL u. a. | Compiler; Clang, LLD, Kopfdateien und Bibliotheken verkleinert in den Paketen |
| encounter/dawn (Windows) | `v20260807.225922` | BSD-3-Clause | Grafikbibliothek, `webgpu_dawn.dll` im Windows-Paket. Mitgelieferte `dxcompiler.dll` und `dxil.dll` (Microsoft) kommen **nicht** ins Paket |
| .NET Laufzeit | 9.0.21 | MIT | Einrichtung und Übersetzer in den Paketen |
| YamlDotNet | siehe Übersetzer | MIT | in der Einrichtung |
| glibc 2.35, libstdc++ 13, Linux-Kopfdateien | Ubuntu 22.04 | LGPL-2.1, GPL-3.0 mit Ausnahme, GPL-2.0 mit Ausnahme | nur zum Binden auf dem Rechner des Spielers, im Linux-Paket |
| AppImage type2-runtime | sha256 `2fca8b44…` | MIT, darin squashfuse (BSD) und libfuse (LGPL-2.1) | Kopf des AppImage |
| Tomlyn | `2.10.1` | BSD-2-Clause | liest TOML im Übersetzer, `Tomlyn.dll` liegt den Paketen bei |
| Mozilla-Stammzertifikate (`cacert.pem` von curl.se) | Stand 13.08.2026 | MPL-2.0 | Laufzeit, liegt dem Linux-Paket bei |
