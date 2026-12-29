#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)
: "${Z3_FULL_LVGL_SDK:?Set exported Full LVGL SDK path}"
build=$(mktemp -d);trap 'rm -rf "$build"' EXIT HUP INT TERM
p="$root/plugins/entity-ui"; sdk="$root/sdk"; lv="$Z3_FULL_LVGL_SDK"
${CC:-cc} -std=c11 -Wall -Wextra -Werror -Wpedantic -DLV_CONF_SKIP -DLV_LVGL_H_INCLUDE_SIMPLE -DLV_USE_OBJ_NAME=1 \
 -I"$p/include" -I"$root/framework/ui/include" -I"$sdk/include" -I"$sdk/third_party/yyjson" -I"$lv/include" -I"$lv/include/lvgl-source" -I"$lv/include/lvgl-source/include" \
 "$p/tests/chrome_regions_test.c" "$p/src/navigation_region.c" "$p/src/navigation_view.c" "$sdk/src/ui/workspace.c" "$p/src/statusbar_region.c" "$p/src/z3_theme_palette.c" "$root/framework/ui/src/i18n.c" "$sdk/src/serialization/resource.c" "$sdk/src/serialization/types.c" "$sdk/third_party/yyjson/yyjson.c" \
 "$lv/lib/liblvgl.so.9" -Wl,-rpath,"$lv/lib" -lm -o "$build/test"
"$build/test"
