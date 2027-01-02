#!/bin/bash
# Quelltext zu den Paketen (GPL-3.0) nach work/paket/MadWorld-<Version>-source.tar.xz, gehoert bei einer Weitergabe daneben. Stand ist der letzte Commit.
set -euo pipefail
cd "$(dirname "$0")/../.."
VERSION=${1:-${VERSION:-v0.1.5}}
[ -z "$(git status --porcelain)" ] || echo "Achtung: Aenderungen ohne Commit fehlen in MadWorld-$VERSION-source.tar.xz"
# Ohne die Testdaten fuer Mario Kart aus der Vorlage: Herkunft und Lizenz sind nicht belegt, zum Bauen braucht sie niemand
git archive --prefix=MadWorld-Quellen/ HEAD . ':(exclude,glob)engine/wiicompiled/translator/tests/**/RetroWfcPayload/binary/*' | xz -T2 > "work/paket/MadWorld-$VERSION-source.tar.xz"
rm -f work/paket/MadWorld-Quellen.tar.xz
