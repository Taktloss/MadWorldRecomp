#!/bin/bash
# Bricht die Einrichtung beim Bauen ab und prueft, dass sie danach weitermacht und beschaedigte Teile neu baut. Ohne Fenster, etwa 4 min.
# test_fortsetzen.sh <entpackter Disc-Ordner> [Kerne]; nimmt work/paket/linux mit der Einrichtung aus work/paket/werkzeug-linux-x64
set -eu
cd "$(dirname "$0")/../.."
DISC=$(realpath "$1") KERNE=${2:-4} P=$PWD/work/paket O=$PWD/work/test_fortsetzen
rm -rf "$O"; mkdir -p "$O/paket" "$O/ziel"
for f in "$P"/linux/*; do [ "$(basename "$f")" = werkzeug ] || ln -s "$f" "$O/paket/"; done
ln -s "$P/werkzeug-linux-x64" "$O/paket/werkzeug"
lauf() { taskset -c "0-$((KERNE - 1))" nice -n 15 "$O/paket/werkzeug/einrichtung" --paket "$O/paket" --ziel "$O/ziel" --kerne "$KERNE" "$@"; }
abbruch() { # abbruch TEILE ARGUMENTE…: beendet wie das Startfenster, sobald so viele Teile fertig sind
  local n=$1; shift; mkfifo "$O/rohr"
  lauf --begleitet "$@" < "$O/rohr" > "$O/ausgabe" & local pid=$!
  exec 8> "$O/rohr"; rm "$O/rohr"
  until [ "$(ls "$O/ziel/work/teile/"*.summe 2>/dev/null | wc -l)" -ge "$n" ]; do kill -0 $pid || { cat "$O/ausgabe"; exit 1; }; sleep .5; done
  exec 8>&-; wait $pid || true
}
fehler() { echo "FEHLER: $*"; exit 1; }
abbruch 8 --disc "$DISC"
grep -q "Beginnt von vorn" "$O/ziel/einrichtung.log" || fehler "erster Lauf"
set -- "$O/ziel/work/teile/"*.summe; FERTIG=$#
echo "abgebrochen mit $FERTIG Teilen"
KAPUTT=${1%.summe}; truncate -s 100 "$KAPUTT"       # wie nach einem Stromausfall
sleep 1.1; touch "$O/zeit"
abbruch $((FERTIG + 3))
grep -q "Setzt die abgebrochene Einrichtung fort" "$O/ziel/einrichtung.log" || fehler "setzt nicht fort"
! grep -q "translate-recursive" "$O/ziel/einrichtung.log" || fehler "wandelt den Spielcode noch einmal um"
cp "$O/ziel/einrichtung.log" "$O/zweiter.log"; echo "zweiter Abbruch mit $(ls "$O/ziel/work/teile/"*.summe | wc -l) Teilen"
for s in "${@:2}"; do [ ! "${s%.summe}" -nt "$O/zeit" ] || fehler "$(basename "$s") doppelt gebaut"; done
A=$SECONDS; lauf > "$O/ausgabe" || { tail -3 "$O/ausgabe"; fehler "dritter Lauf"; }
[ -x "$O/ziel/spiel/WiiCompiled" ] && [ -e "$O/ziel/spiel/fassung.txt" ] && [ ! -e "$O/ziel/work/teile" ] || fehler "Spiel fehlt"
cat "$O/zweiter.log" "$O/ziel/einrichtung.log" | grep -q -- "-o work/teile/$(basename "$KAPUTT").neu" || fehler "beschädigtes Teil nicht neu gebaut"
lauf --pruefen || fehler "Fassung stimmt nicht"
echo "in Ordnung: fertig nach weiteren $((SECONDS - A)) s"; grep -m2 "Teile\|Setzt" "$O/ziel/einrichtung.log"
