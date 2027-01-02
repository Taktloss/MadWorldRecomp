#!/bin/bash
# Schreibt work/paket/SHA256SUMS.txt fuer die Release-Dateien. Aufruf: pruefsummen.sh [Version]
set -euo pipefail
cd "$(dirname "$0")/../.."
VERSION=${1:-${VERSION:-v0.1.5}}
P=work/paket
FILES=("MadWorld-$VERSION-Windows-x64.zip" "MadWorld-$VERSION-Linux-x86_64.AppImage" "MadWorld-$VERSION-source.tar.xz" "MadWorld-Windows.zip" "MadWorld-x86_64.AppImage")
for name in "${FILES[@]}"; do [ -f "$P/$name" ] || { echo "Es fehlt: $P/$name"; exit 1; }; done
(cd "$P" && sha256sum "${FILES[@]}" > SHA256SUMS.txt)
cat "$P/SHA256SUMS.txt"
