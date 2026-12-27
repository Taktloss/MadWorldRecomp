#!/bin/bash
# Wendet patches/aurora/*.patch der Reihe nach auf ref/aurora-wiicompiled an und erkennt, wie viele davon schon drin sind.
# Spätere Patches dürfen dieselben Stellen ändern wie frühere: verglichen wird der ganze Stand, nicht jeder Patch einzeln.
set -euo pipefail
cd "$(dirname "$0")/.."
ref=${AURORA:-ref/aurora-wiicompiled}
patches=("$PWD"/patches/aurora/*.patch)
export GIT_INDEX_FILE; GIT_INDEX_FILE=$(mktemp -u)
trap 'rm -f "$GIT_INDEX_FILE"' EXIT
same() { git -C "$ref" diff --quiet --ignore-submodules; }
git -C "$ref" read-tree HEAD
applied=-1; same && applied=0
for i in "${!patches[@]}"; do
  git -C "$ref" apply --cached "${patches[$i]}" || { echo "Aurora-Patch passt nicht: ${patches[$i]}"; exit 1; }
  if same; then applied=$((i + 1)); fi
done
if [ "$applied" -lt 0 ]; then
  echo "$ref hat Änderungen, die in keinem Patch stehen:"; git -C "$ref" diff --stat --ignore-submodules; exit 1
fi
for patch in "${patches[@]:$applied}"; do
  git -C "$ref" apply "$patch"
  echo "Aurora-Patch angewendet: $(basename "$patch")"
done
