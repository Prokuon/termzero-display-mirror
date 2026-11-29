#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
APP_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
ROOT_DIR=$(CDPATH= cd -- "$APP_DIR/../.." && pwd)
BUILD_DIR=${CARDPUTER_DISPLAY_MIRROR_BUILD_DIR:-"$APP_DIR/build/aarch64"}
SPECS_FILE="$BUILD_DIR/aarch64-linux-gnu.specs"

if [[ -x "$ROOT_DIR/scripts/cz-env" ]]; then
  run_env=("$ROOT_DIR/scripts/cz-env")
else
  run_env=()
fi

mkdir -p "$BUILD_DIR"
"${run_env[@]}" aarch64-linux-gnu-gcc -dumpspecs > "$SPECS_FILE"
"${run_env[@]}" cmake \
  -S "$APP_DIR" \
  -B "$BUILD_DIR" \
  -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$APP_DIR/cmake/aarch64-linux-gnu.cmake" \
  -DCMAKE_C_FLAGS="-specs=$SPECS_FILE" \
  -DCMAKE_EXE_LINKER_FLAGS="-specs=$SPECS_FILE"
"${run_env[@]}" cmake --build "$BUILD_DIR"

file "$BUILD_DIR/cardputer-display-mirror"
