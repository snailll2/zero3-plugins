# Entity UI Ring（实体卡片 · 环形）

环形仪表风格的设备实体卡片，独立签名原生包，与现有 `entity-ui` 并存。
同一屏幕、甚至同一网格里可以混排两种风格：现有实体卡保持原样，环形卡由用户
在卡片设计器里逐卡添加（组件库「环形卡片」分组）。

## 机制

| 部分 | 说明 |
|---|---|
| 包形态 | `runtime: native-ui` + `protocol: z3-ui-native-v1` + `ui_extension: widget-factory`（与 entity-ui 相同机制） |
| 组件 | `ring.switch`、`ring.input_boolean`、`ring.light`、`ring.sensor`、`ring.binary_sensor`、`ring.climate`、`ring.cover`、`ring.fan`（renderer `lvgl9`） |
| 挂载 | 宿主 `feature_widget_host`（host ABI `zero3-freelayout-host-v1`，包作用域注册，最多 8 个工厂包共存） |
| 视觉 | 圆环仪表（LVGL `lv_arc`，270°）+ 中心语义图标 + 大号数值；开=accent 环，关=暗色细环；1 格紧凑、≥2×2 丰富布局（右栏名称/状态/控件行） |
| 字体/图标/主题 | 全部经宿主 `z3_widget_font` / `z3_widget_icon` / `z3_widget_set_theme` 提供；面板字体缺失时回退 weak `z3_px*`/`z3_bold*` 再回退 Montserrat |
| 交互 | 可开关类点按=主开关（`set_power`）；传感器/二态/窗帘/空调点按=进详情（`z3_widget_request_detail`）；丰富布局：灯光亮度滑条、空调 −/+ 温度步进（范围取 `set_temperature` action spec）、窗帘 开/停/关、风扇 ± 风速 |
| 动作值 | 与 entity-ui 相同约定：`set_power` 布尔、`set_brightness`/`set_cover_position`/`set_fan_percent` 整数（范围取 action spec）、`set_temperature` 实数、`stop_cover` 空参；动作被拒时卡片短暂提示原因（离线/状态变化/频繁/未接受） |

## 构建

```sh
# 宿主（容器内）+ 冒烟测试（真实 widget registry + LVGL 帧捕获）
cmake -S plugins/entity-ui-ring -B /tmp/ring-build \
  -DRING_UI_BUILD_SMOKE_TEST=ON -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/ring-build --parallel
# 测试二进制链接宿主导出的 Full LVGL，运行时需要它的库路径
LD_LIBRARY_PATH=<Z3_FULL_LVGL_SDK_DIR>/lib \
  ctest --test-dir /tmp/ring-build --output-on-failure

# ARM（ZERO3 面板），签名打包
cmake -S plugins/entity-ui-ring -B /tmp/ring-arm \
  -DCMAKE_TOOLCHAIN_FILE=<target toolchain> \
  -DZ3_FULL_LVGL_SDK_DIR=<sdk/targets/zero3-linux-arm/full-lvgl> \
  -DZ3_DEVICE_PLUGIN_SIGN_KEY=<publisher key>
cmake --build /tmp/ring-arm --target entity-ui-ring_package
```

签名包默认落在构建目录 `entity-ui-ring.z3pkg`；独立构建也可用 `tools/build-plugin-package.py`。

## 边界

- v1 覆盖上述 8 类实体；其余实体类型继续由 entity-ui 渲染（互不影响）。
- 未实现实例配置（instance_schema）；卡片 `plugin_config` 在 v1 被忽略。
- 设计器里的网页预览显示中性占位；实际外观以真机为准。
- 窗帘/传感器等只读实体在没有可用动作时只展示状态，不显示控件。
