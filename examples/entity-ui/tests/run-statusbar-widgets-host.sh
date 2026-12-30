#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)
: "${Z3_FULL_LVGL_SDK:?Set exported Full LVGL SDK path}"
build=$(mktemp -d);trap 'rm -rf "$build"' EXIT HUP INT TERM
p="$root/plugins/entity-ui"; sdk="$root/sdk"; lv="$Z3_FULL_LVGL_SDK"
${CC:-cc} -std=c11 -Wall -Wextra -Werror -Wpedantic -D_GNU_SOURCE -DLV_CONF_SKIP -DLV_LVGL_H_INCLUDE_SIMPLE \
 -I"$p/include" -I"$root/framework/ui/include" -I"$root/framework/ui/src" -I"$sdk/include" -I"$sdk/third_party/yyjson" -I"$lv/include" -I"$lv/include/lvgl-source" -I"$lv/include/lvgl-source/include" \
 "$p/tests/statusbar_widgets_test.c" "$p/src/statusbar_widgets.c" "$root/framework/ui/src/widget.c" "$root/framework/ui/src/i18n.c" "$sdk/src/serialization/resource.c" "$sdk/src/serialization/types.c" "$sdk/third_party/yyjson/yyjson.c" \
 "$lv/lib/liblvgl.so.9" -Wl,-rpath,"$lv/lib" -lm -o "$build/test"
"$build/test"
