# 构建、安装与升级（R100-A89）

## 1. 平台前置条件

2.5.0 依赖两项平台改动，只换插件包不够：

- 实例 Schema 字段上限 20：Core decoder、实例配置合并器、签名包构建器（`sdk/tools/build-plugin-package.py --ui-instance-settings`）和 Web 草稿校验一致；全局 Settings 上限仍是 12。
- 可选资源槽：签名 preview 的 `min_resources`（layout v5+）由 Core 布局解析、`zero3-ui` Native 宿主、`zero3-web` 包预览视图以及 Web 设计器/插件中心共同支持。

`zero3-core`、`zero3-ui`、`zero3-web` 及 `web/` 树在同一轮平台升级里一起更换，最后才安装插件包。旧宿主把 `min_resources` 当未知键、把 19 字段实例 Schema 判为非法。

## 2. ARM 构建

在同一棵源码树里用设备工具链导出目标 Full LVGL SDK，其 Build ID 必须等于设备 `liblvgl.so.9` 的 Build ID：

```sh
cmake --build <platform-build> --target zero3-core zero3-ui z3_full_sdk_export
cmake -S ui-plugins/monitoring-dashboard -B <plugin-build> \
  -DCMAKE_TOOLCHAIN_FILE=<arm.cmake> \
  -DZ3_FULL_LVGL_SDK_DIR=<platform-build>/full-lvgl-sdk \
  -DMONITORING_UI_BUILD_SMOKE_TEST=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build <plugin-build> --target monitoring-dashboard-ui
python3 -I sdk/tools/build-plugin-package.py monitoring-dashboard-ui 2.5.0 \
  <plugin-build>/monitoring-dashboard-ui.so monitoring-dashboard-ui-2.5.0-arm.z3pkg \
  --protocol z3-ui-native-v1 --manifest ui-plugins/monitoring-dashboard/manifest.json \
  --ui-settings ui-plugins/monitoring-dashboard/settings.json \
  --ui-instance-settings ui-plugins/monitoring-dashboard/instance.schema.json \
  --ui-preview ui-plugins/monitoring-dashboard/preview.json \
  --sign-key /secure/publisher.pem
```

本机 cmake 4.4.5 只给 `Z3_FULL_LVGL_SDK_DIR` 时报 `Could not find Zero3FullLVGL`，需同时传 `-DZero3FullLVGL_DIR=<sdk>/lib/cmake/Zero3FullLVGL`（`tools/build-target.sh` 未带这一项）。发布者密钥必须是设备信任的那一个；开发公钥不能用于量产信任库。

## 3. 安装与配置

1. 备份布局。维护窗口内经包管理器安装唯一包：上传（`/api/v3/package-manager/uploads`）→ 检查（`inspect` 得到 `signature_verified` 的 review）→ 提交（`commit`），由包服务重启宿主后生效。
2. 数据源 Connector 先发布 `sensor` Resource，并为需要趋势的字段启用平台历史记录。UI 插件本身不采集。
3. 在 Web 布局设计器的卡片库添加“独立 UI 插件”，选择 `monitoring-dashboard-ui`。第一个 `sensor` 槽必填，后两个可选；绑定写法为单个 ID 或 `z3-bind:id0|id1|id2`（只能从末尾省略），整串不超过 179 字节。
4. 实例属性按签名 Schema 填写：`field` 数值字段，`overlay_1`/`overlay_2` 叠加字段（`-` 不启用），`overlay_slots` 0–8（第一个叠加槽 + 3 × 第二个叠加槽），`chart` 0 折线、1 柱状、2 面积、3 散点、4 仪表、5 环形，`dual_axis` 允许两种单位，`time_window` 0 或 300/900/3600/21600/86400 秒，`left_min`…`right_max` 为 `auto` 或有限数值，`threshold_warning`/`threshold_critical` 为 `off` 或数值，`history_points` 24–120，`refresh_ms` 1000–30000。
5. 保存布局后按固件流程重载。空间不足时小卡片降级为数值/弧形，详情保留完整图表。公共 Web preview 是默认字段的声明式示意，不是 LVGL 实时渲染。

实例例子见 `examples/`（单个、跨 Resource、双轴、高级图表）。其中的 Resource ID 仅作示例。

## 4. 迁移

- **V2.4（`schema_version: 2`）实例**：原样有效，新增字段取签名默认值。
- **V1 四槽卡片**（`schema_version: 1`、四个 Resource）：2.5.0 拒绝挂载。升级前用 `tools/split_v1_component.py <component.json> --global-settings <settings.json>` 离线拆成多张 V2 卡片草稿，核对坐标后导入布局；该脚本不改写现有布局。
- **旧独立 Web 插件 `monitoring-dashboard`**（1.3.0 之前）：配置在另一条 Settings 记录里，不会自动迁移；确认原生卡片可用后经维护入口卸载，不要误删 `monitoring-dashboard-ui`。

## 5. Host 验证

```sh
export Z3_FULL_LVGL_SDK_DIR=/absolute/path/x86_64/full-lvgl-sdk
sh tools/build-host-test.sh          # LVGL 9.6 framebuffer 渲染（需要测试用 thorvg_guard）
export ZERO3_ROOT=/absolute/path/zero3
export YYJSON_DIR="$ZERO3_ROOT/sdk/third_party/yyjson"
sh tools/validate-schemas.sh         # 全局 4 / 实例 19 字段，20 接受、21 拒绝
sh tools/validate-layout.sh          # 签名 preview 解析
python3 -I tests/migration_test.py
python3 -I tests/package_contract_test.py <built-package> <public-key.pem> <built-plugin.so>
node framework/tests/monitoring_metric_web_test.js <web> native-ui   # 设计器/插件中心校验器
```

平台侧回归：`z3_ui_native_sdk_v2`/`v3`（可选槽挂载）、`ui_layout_v5`、`ui_instance_config`、`ui_layout_web_v5`/`v6`、`ui_instance_web`。Host 验证不替代 ARM 实机的签名安装、真实历史库和物理屏幕验收。
