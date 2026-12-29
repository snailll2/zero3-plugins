#!/bin/sh
set -eu
NATIVE="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
ROOT="$NATIVE"
: "${CMAKE_TOOLCHAIN_FILE:?Set CMAKE_TOOLCHAIN_FILE to the target Buildroot toolchain file}"
: "${Z3_FULL_LVGL_SDK_DIR:?Set Z3_FULL_LVGL_SDK_DIR to the exact target Full LVGL SDK export}"
: "${Z3_PUBLISHER_KEY:?Set Z3_PUBLISHER_KEY to the offline publisher signing key}"
: "${ZERO3_PACKAGE_TOOL:?Set ZERO3_PACKAGE_TOOL to sdk/tools/build-plugin-package.py from the matching Zero3 source}"
BUILD_DIR="${BUILD_DIR:-$ROOT/build/monitoring-dashboard-ui-arm}"
VERSION="$(python3 -c 'import json,sys;print(json.load(open(sys.argv[1]))["version"])' "$NATIVE/manifest.json")"
OUTPUT="${OUTPUT:-$ROOT/dist/monitoring-dashboard-ui-$VERSION-arm.z3pkg}"

cmake -S "$NATIVE" -B "$BUILD_DIR" \
  -DCMAKE_TOOLCHAIN_FILE="$CMAKE_TOOLCHAIN_FILE" \
  -DZ3_FULL_LVGL_SDK_DIR="$Z3_FULL_LVGL_SDK_DIR" \
  -DMONITORING_UI_BUILD_SMOKE_TEST=OFF \
  -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" --target monitoring-dashboard-ui --parallel
ELF="$BUILD_DIR/monitoring-dashboard-ui.so"
MACHINE="$(readelf -h "$ELF" | sed -n 's/^[[:space:]]*Machine:[[:space:]]*//p')"
case "$MACHINE" in
  *ARM*) ;;
  *) echo "Refusing to package non-ARM ELF: $MACHINE" >&2; exit 3 ;;
esac
python3 "$NATIVE/tools/package.py" --elf "$ELF" --key "$Z3_PUBLISHER_KEY" \
  --packer "$ZERO3_PACKAGE_TOOL" --output "$OUTPUT"
echo "ARM package created: $OUTPUT"
