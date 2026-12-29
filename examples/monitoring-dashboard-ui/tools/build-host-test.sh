#!/bin/sh
set -eu
NATIVE="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
ROOT="$NATIVE"
: "${Z3_FULL_LVGL_SDK_DIR:?Set Z3_FULL_LVGL_SDK_DIR to a host Full LVGL SDK export}"
BUILD_DIR="${BUILD_DIR:-$ROOT/build/monitoring-dashboard-ui-host}"
cmake -S "$NATIVE" -B "$BUILD_DIR" \
  -DZ3_FULL_LVGL_SDK_DIR="$Z3_FULL_LVGL_SDK_DIR" \
  -DMONITORING_UI_BUILD_SMOKE_TEST=ON \
  -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" --parallel
LD_LIBRARY_PATH="$Z3_FULL_LVGL_SDK_DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  ctest --test-dir "$BUILD_DIR" --output-on-failure
