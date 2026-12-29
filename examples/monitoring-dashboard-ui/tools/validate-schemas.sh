#!/bin/sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
ZERO3_ROOT="${ZERO3_ROOT:-$(CDPATH= cd -- "$ROOT/../.." && pwd)}"
if [ -z "$ZERO3_ROOT" ] || [ ! -f "$ZERO3_ROOT/framework/services/settings/ui_settings_schema.c" ]; then
  echo "Set ZERO3_ROOT to the matching Zero3 source tree" >&2
  exit 2
fi
YYJSON_DIR="${YYJSON_DIR:?Set YYJSON_DIR to the yyjson source directory}"
OUT="${TMPDIR:-/tmp}/monitoring-dashboard-ui-schema-validate"
cc -std=c11 -Wall -Wextra -Werror -Wpedantic \
  -I"$ZERO3_ROOT/sdk/include" \
  -I"$ZERO3_ROOT/framework/services/settings" \
  -I"$YYJSON_DIR" \
  "$ZERO3_ROOT/framework/services/settings/settings.c" \
  "$ZERO3_ROOT/sdk/src/serialization/settings_schema.c" \
  "$ZERO3_ROOT/framework/services/settings/ui_settings_schema.c" \
  "$YYJSON_DIR/yyjson.c" \
  "$ROOT/tests/schema_validate.c" -pthread -o "$OUT"
"$OUT" "$ROOT/settings.json" "$ROOT/instance.schema.json"
python3 "$ROOT/tests/schema_limit_test.py" "$OUT" "$ROOT/settings.json" "$ROOT/instance.schema.json"
