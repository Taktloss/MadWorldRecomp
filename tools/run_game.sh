#!/bin/bash
# Startet das gebaute Spiel. Einstellungen, NAND und Protokolle liegen in work/run, nicht im Benutzerordner.
# run_game.sh [Sekunden, nach denen es beendet wird]; Ausgabe zusaetzlich in work/run/letzter_lauf.log
# run_game.sh foto SEK [SEK ...]: ohne Fenster (gamescope) und stumm, Bilder nach SEK Sekunden in work/run/bild_SEK.png
cd "$(dirname "$0")/.."
D=$PWD/work/run/WiiCompiled; mkdir -p "$D"
[ -f "$D/Config.toml" ] || cat > "$D/Config.toml" <<T
[video]
widescreen = true
force_aspect = true
vsync = true

[network]
enabled = false

[paths]
dvd_root = "$PWD/work/disc"
nand_root = "$PWD/work/run/nand"
T
mkdir -p work/run/nand
# Absturzberichte enthalten den Spielspeicher (je etwa 150 MB): nur die letzten vier behalten
ls -1dt "$D"/Logs/base_* 2>/dev/null | tail -n +5 | xargs -r -d '\n' rm -rf --
export XDG_DATA_HOME=$PWD/work/run
EXE=$(find work/build-game -maxdepth 2 -type f -name WiiCompiled -perm -u+x | head -1)
[ -n "$EXE" ] || { echo "Programm fehlt, zuerst tools/build_game.sh"; exit 1; }
if [ "${1:-}" = foto ]; then
  shift
  [[ "$*" =~ ^[0-9]+(\ [0-9]+)*$ ]] || { echo "foto: nur ganze Sekunden, zum Beispiel: foto 5 9"; exit 2; }
  export EXE ZEITEN="$*" ZIEL=$PWD/work/run WIICOMPILED_NO_FATAL_POPUP=1
  # Stumm: SDL nimmt den Ton im gleichen Takt ab, gibt ihn aber nicht aus. Mit Ton: SDL_AUDIO_DRIVER= vorher selbst setzen
  export SDL_AUDIO_DRIVER="${SDL_AUDIO_DRIVER-dummy}"
  rm -f work/run/bild_*.png
  exec > work/run/letzter_lauf.log 2>&1
  timeout -k 5 $(( $(printf '%s\n' "$@" | sort -n | tail -1) + 20 )) \
    gamescope --backend headless -W 1280 -H 720 -- bash -c '
      "$EXE" & P=$!; T=0
      for S in $ZEITEN; do
        sleep $((S - T)); T=$S
        kill -0 $P 2>/dev/null || break
        gamescopectl screenshot "$ZIEL/bild_$S.png"
      done
      sleep 2; kill -9 $P 2>/dev/null; wait $P; echo "Spiel beendet, Code $? (137 = vom Skript beendet)"'
  exit
fi
[ -n "${1:-}" ] && set -- timeout -k 3 "$1" || set --
exec > >(tee work/run/letzter_lauf.log) 2>&1
"$@" "$EXE"; echo "Ende mit Code $?"
