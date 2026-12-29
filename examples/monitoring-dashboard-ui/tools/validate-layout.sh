#!/bin/sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
ZERO3_ROOT="${ZERO3_ROOT:?Set ZERO3_ROOT to the matching Zero3 source tree}"
YYJSON_DIR="${YYJSON_DIR:?Set YYJSON_DIR to the yyjson source directory}"
OUT="${TMPDIR:-/tmp}/monitoring-dashboard-ui-layout-validate"
cc -std=gnu11 -Wall -Wextra -Werror -Wpedantic \
  -I"$ZERO3_ROOT/sdk/include" \
  -I"$ZERO3_ROOT/framework/ui/include" -I"$YYJSON_DIR" \
  "$ZERO3_ROOT/sdk/src/serialization/types.c" \
  "$ZERO3_ROOT/sdk/src/serialization/resource.c" \
  "$ZERO3_ROOT/framework/ui/src/ui.c" \
  "$ZERO3_ROOT/framework/ui/src/widget.c" \
  "$ZERO3_ROOT/framework/ui/src/i18n.c" \
  "$ZERO3_ROOT/framework/ui/src/ui_layout.c" \
  "$YYJSON_DIR/yyjson.c" "$ROOT/tests/layout_validate.c" -lm -o "$OUT"
"$OUT" "$ROOT/preview.json"
