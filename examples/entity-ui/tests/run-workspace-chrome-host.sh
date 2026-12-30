#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)
: "${Z3_FULL_LVGL_SDK:?Set path to the exported real Full LVGL SDK}"
build=$(mktemp -d);trap 'rm -rf "$build"' EXIT HUP INT TERM
inc="$root/plugins/freelayout/include"; sdk="$root/sdk"; lv="$Z3_FULL_LVGL_SDK"
cc=${CC:-cc}
# Compile product model and borrowed-slot adapter against the actual LVGL ABI.
"$cc" -std=c11 -Wall -Wextra -Werror -Wpedantic -DLV_CONF_SKIP -DLV_LVGL_H_INCLUDE_SIMPLE -DLV_USE_OBJ_NAME=1 \
 -I"$inc" -I"$sdk/include" -I"$sdk/third_party/yyjson" -I"$lv/include" -I"$lv/include/lvgl-source" -I"$lv/include/lvgl-source/include" \
 "$root/plugins/freelayout/tests/workspace_chrome_lvgl_test.c" "$root/plugins/freelayout/src/workspace_chrome_lvgl.c" "$root/plugins/freelayout/src/workspace_chrome.c" "$sdk/src/ui/workspace.c" "$sdk/third_party/yyjson/yyjson.c" \
 "$lv/lib/liblvgl.so.9" -Wl,-rpath,"$lv/lib" -lm -o "$build/test"
"$build/test"
