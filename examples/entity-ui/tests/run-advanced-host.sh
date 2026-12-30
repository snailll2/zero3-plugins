#!/bin/sh
set -eu
# Usage: sh run-advanced-host.sh FULL_LVGL_SDK
# Actual shared LVGL; Editor asset declarations and default font are fixture-only.
SDK=$(realpath "$1"); ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)
P="$ROOT/plugins/entity-ui"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT HUP INT TERM
export LD_LIBRARY_PATH="$SDK/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
LVGL_HEADERS="$SDK/include/lvgl-source"
if [ ! -f "$LVGL_HEADERS/lvgl.h" ]; then
 LVGL_HEADERS="$ROOT/sdk/targets/shared/full-lvgl/include/lvgl-source"
fi
# The module is built with the same real LVGL shared library and host ABI.
# Fixture fonts are supplied by the test host only, not by the module.
set -- -std=gnu11 -O0 -g -DLV_CONF_SKIP -DLV_LVGL_H_INCLUDE_SIMPLE -DLV_USE_OBJ_NAME=1 \
 -I"$LVGL_HEADERS" -I"$LVGL_HEADERS/include" \
 -I"$P/include" -I"$P/tests/host-fixture" \
 -I"$ROOT/sdk/include" -I"$ROOT/framework/ui/include" -I"$ROOT/sdk/third_party/yyjson"
cc "$@" -fPIC -shared -fvisibility=hidden -DZ3_FREELAYOUT_DYNAMIC_MODULE=1 \
 "$P/src/free_card_adapter.c" "$P/src/statusbar_widgets.c" "$P/src/freelayout_module_entry.c" \
 "$P/src/z3_free_card_lvgl.c" "$P/src/z3_free_card.c" "$P/src/ha_free_layout.c" \
 "$P/src/z3_fan_asset.c" "$P/src/z3_theme_palette.c" "$P/src/entity_card_templates.c" \
 -L"$SDK/lib" -Wl,-rpath,"$SDK/lib" -l:liblvgl.so.9 -lm -o "$T/freelayout-ui.so"
# Exercise both the static test adapter and actual dynamically loaded module.
for mode in static dynamic; do
 if [ "$mode" = static ]; then
  set -- "$@" "$P/src/free_card_adapter.c" "$P/src/statusbar_widgets.c"
 else
  # Remove the appended static adapter path, retain the original compiler flags.
  set -- -std=gnu11 -O0 -g -DLV_CONF_SKIP -DLV_LVGL_H_INCLUDE_SIMPLE -DLV_USE_OBJ_NAME=1 \
   -I"$LVGL_HEADERS" -I"$LVGL_HEADERS/include" \
   -I"$P/include" -I"$P/tests/host-fixture" \
   -I"$ROOT/sdk/include" -I"$ROOT/framework/ui/include" -I"$ROOT/sdk/third_party/yyjson" \
   -DZ3_TEST_DYNAMIC_MODULE=1 -rdynamic
 fi
 cc "$@" "$P/tests/advanced_card_test.c" "$P/src/z3_free_card_lvgl.c" "$P/src/z3_free_card.c" "$P/src/ha_free_layout.c" "$P/src/z3_fan_asset.c" "$P/src/z3_theme_palette.c" "$P/src/entity_card_templates.c" \
  "$ROOT/framework/ui/src/widget.c" "$ROOT/framework/ui/src/i18n.c" "$ROOT/sdk/src/serialization/types.c" "$ROOT/sdk/src/serialization/resource.c" "$ROOT/sdk/third_party/yyjson/yyjson.c" \
  -L"$SDK/lib" -Wl,-rpath,"$SDK/lib" -l:liblvgl.so.9 -lm -ldl -o "$T/test-$mode"
 if [ "$mode" = static ]; then "$T/test-$mode"; else "$T/test-$mode" "$T/freelayout-ui.so"; fi
done
