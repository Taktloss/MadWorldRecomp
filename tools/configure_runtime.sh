#!/bin/bash
# Konfiguriert die Laufzeit ohne Spielcode. Danach: ninja -C work/build-runtime -j12 mkw_runtime
cd "$(dirname "$0")/.."
tools/patch_aurora.sh || exit 1
exec cmake -S engine/wiicompiled/runtime -B work/build-runtime -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DMKW_AURORA_DIR=$PWD/ref/aurora-wiicompiled -DFETCHCONTENT_BASE_DIR=$PWD/work/deps \
  -DAURORA_DAWN_PROVIDER=package -DAURORA_SDL3_PROVIDER=vendor \
  -DAURORA_DAWN_PACKAGE_URL_HASH=SHA256=2a4523426ab9b3a8970b4e151c3b005304ad37c2c01bcff80c78fffe486fc768 \
  -DMKW_NATIVE_PREBUILT_EXPORT_DIR=$PWD/work/build-runtime/export -DMKW_BUILD_PLATFORM_TESTS=OFF "$@"
