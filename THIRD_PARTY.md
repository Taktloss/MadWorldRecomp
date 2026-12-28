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
Offen vor der ersten Veröffentlichung: Das Dawn-Paket enthält weitere Teile (sicher SPIRV-Tools und Abseil, beide Apache-2.0); die vollständige Liste fehlt.
Außerdem müssen die fertigen Pakete diesen Ordner mitliefern.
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
