#!/bin/bash
# Baut die Tests der Laufzeit (ohne Spielcode) nach work/build-tests und laesst sie laufen. Hoechstens 4 Kerne.
# Nicht dabei: die GX-Tests, sie brauchen Auroras eigene Tests.
cd "$(dirname "$0")/.."
taskset -cp 0-3 $$ >/dev/null; renice -n 15 $$ >/dev/null
D=work/build-tests
mkdir -p $D
tools/configure_runtime.sh -B $D -DMKW_BUILD_PLATFORM_TESTS=ON > $D/configure.log 2>&1 || { tail -5 $D/configure.log; exit 1; }
ZIELE=$(comm -12 \
  <(grep -oE 'add_executable\(mkw_[a-z0-9_]+tests' engine/wiicompiled/runtime/cmake/PlatformTests.cmake | cut -d'(' -f2 | sort -u) \
  <(ninja -C $D -t targets all | grep -oE '^mkw_[a-z0-9_]+: phony' | cut -d: -f1 | sort -u))
ninja -C $D -k0 -j4 $ZIELE > $D/bau.log 2>&1 || grep -E "error|undefined" $D/bau.log | head -20
ctest --test-dir $D -j4 --timeout 60 --output-on-failure | tail -12
exit "${PIPESTATUS[0]}"
