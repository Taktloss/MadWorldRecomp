#!/bin/bash
# Erster Start des Windows-Pakets unter Wine, ohne Fenster und stumm, in eigener Wine-Umgebung. Braucht etwa 3 min.
# WAHL=1: ohne MADWORLD_ORDNER, der Zielordner steht in platz.txt und wird auf der Seite "Wohin soll das Spiel?" bestaetigt (a_wahl.png)
# [SCHLUESSEL=<Datei>] [WAHL=1] test_windows.sh <Disc-Datei oder Ordner> [SEK nach dem Bauen]: Bilder und lauf.log in work/test_winpaket
set -eu
cd "$(dirname "$0")/../.."
export WARTEN=${2:-25} ORT=$PWD/work/test_winpaket; QUELLE=$(realpath "$1") DAUER=${DAUER:-400}; export DAUER
exec 9> work/win/test.sperre; flock -n 9 || { echo "Es läuft schon ein Windows-Test"; exit 1; }
rm -rf "$ORT"; mkdir -p "$ORT"
if [ -d "$QUELLE" ]; then export DISC="$ORT/disc"; ln -s "$QUELLE" "$DISC"
else export DISC="$ORT/disc.${1##*.}"; ln "$QUELLE" "$DISC"; fi  # cmd zerlegt Namen mit &
[ -z "${SCHLUESSEL:-}" ] || cp "$SCHLUESSEL" "$ORT/common-key.bin"  # fuer verschluesselte Discs
unzip -q work/paket/MadWorld-Windows.zip -d "$ORT/Neuer Ordner ä"
export WINEPREFIX=$PWD/work/win/prefix WINEDLLOVERRIDES="mshtml,winemenubuilder.exe,winepulse.drv,winealsa.drv,wineoss.drv=d" WINEDEBUG=-all
win() { local pfad="Z:$1"; printf "%s" "${pfad//\//\\}"; }
export ZIEL="$ORT/Spiel ü"; export VORGABE="set MADWORLD_ORDNER=$(win "$ZIEL")"
if [ -n "${WAHL:-}" ]; then
  mkdir -p "$ORT/lokal/MadWorldRecomp" "$ZIEL"; win "$ZIEL" > "$ORT/lokal/MadWorldRecomp/platz.txt"
  export VORGABE="set LOCALAPPDATA=$(win "$ORT/lokal")" MADWORLD_TESTPAD="7 7 7 7 7 7 7 0" SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x1209/0x0001
fi
export WIICOMPILED_NO_FATAL_POPUP=1 WIICOMPILED_SHADER_WAIT=0
[ -d "$WINEPREFIX" ] || timeout 60 wineboot -i >/dev/null 2>&1
exec > "$ORT/lauf.log" 2>&1
timeout -k 5 $((DAUER + WARTEN + 60)) gamescope --backend headless -W 1280 -H 800 -- bash -c '
  cd "$ORT/Neuer Ordner ä/MadWorld"
  wine cmd /c "set SDL_AUDIO_DRIVER=dummy&& $VORGABE&& MadWorld.exe Z:${DISC//\//\\}" & P=$!
  A=$SECONDS; [ -z "${WAHL:-}" ] || { sleep 7; gamescopectl screenshot "$ORT/a_wahl.png"; sleep 8; }; sleep 12; gamescopectl screenshot "$ORT/a_bauen.png"
  while kill -0 $P 2>/dev/null && [ ! -e "$ZIEL/spiel/fassung.txt" ] && [ $((SECONDS - A)) -lt $DAUER ]; do sleep 1; done
  echo "gebaut nach $((SECONDS - A)) s"; sleep "$WARTEN"; gamescopectl screenshot "$ORT/b_spiel.png"; sleep 2
  if kill -0 $P 2>/dev/null; then wineserver -k; echo "vom Skript beendet"; else wait $P; echo "Programm endete selbst, Code $?"; fi'
