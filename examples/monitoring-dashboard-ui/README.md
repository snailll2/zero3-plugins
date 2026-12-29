# Monitoring Metric UI 2.5.0 — Zero3 R100-A89

**单插件交付**：`monitoring-dashboard-ui`，沿用原生 Full LVGL v2 ABI。仅一个 `.z3pkg`，不包含独立 Web Worker、Web 管理插件、数据源连接器、额外数据库或 LVGL 运行库。既有 Plugin Center / 布局设计器负责配置。

- 一个实例一张图表：最多三条独立选择的序列，来自最多三个 `sensor` Resource 槽，最多两个单位轴；多张图表由平台 FreeLayout 排版，不再是插件内部的四槽网格。
- 六种图表：折线、柱状、面积、散点、仪表、环形；每序列最多 120 个历史点，走真实 Resource History 接口。
- V2.5 新增：左右 Y 轴各自固定/自动范围、主序列 warning/critical 参考线、当前值分级配色、常用历史时间窗口。
- **随包的平台改动**（旧平台缺任一项都装不上，必须一起升级）：实例 Schema 共 19 字段，需要平台实例字段上限 20（`Z3_UI_INSTANCE_MAX_FIELDS`，全局 Settings 仍是 12）；签名 preview 声明 `min_resources: 1`，三个 sensor 槽只有第一个必绑，需要布局解析、Native 宿主和设计器支持可选槽。

维护源码直接位于本目录的 `src/`、`tests/` 和 `tools/`；已移除重复的 `native-ui/` 源码目录。功能与字段说明见 `README-v2.5.md`，构建/安装/迁移见 `docs/BUILD_AND_INSTALL.md`，数据契约见 `docs/DATA_SOURCE_CONTRACT.md`，A66 时期的边界分析见 `docs/FACTORY_BOUNDARY.md`。

历史版本字段说明见各版本 README；当前平台集成范围和设备验证以源码根目录的维护说明为准。
