# A66 Factory 与公共设计器边界

> 历史记录（1.3.0 / A66）。其中“四个 Resource 槽”自 2.4 起已改为“一卡一图、一个必绑 + 两个可选 `sensor` 槽”，见 `README-v2.4.md`；“建议平台后续公共任务”第 1 项里原生卡片的实例 Schema 已由卡片实例配置（`sdk/docs/managed-ui.md`）实现，Widget Factory 部分及第 2–5 项仍未实现。

## 本版选择

保留已经可由 A66 原生卡片宿主识别的 `z3_ui_native_entry_full`。一个签名包、一个 legacy native card descriptor、四个 Resource 槽；每槽由实例 Schema 选择六种图表。没有伪造六个可独立拖入的 Widget Factory，也未增加 Core/API 或新 Web Worker。现有 designer 识别 `zero3-ui:monitoring-dashboard-ui` 和 `z3-bind:`，按 package-level Schema 保存 `options.plugin_config`。签名 preview 仍为默认数值示意。

## 为什么不直接声明 6 个 Factory

A66 `sdk/include/z3/widget_factory.h` 的 factory create/update 合约没有所选 Factory 实例配置访问器或 History 读取接口；`sdk/docs/ui-factory-catalog.md` 明确 Widget 只使用 package-level Schema，不能声明 per-Factory instance_schema。历史产品侧的动态 Widget Factory module 装载示例只显式装载 freelayout（旧产品路径已归档）；通用原生卡片选取与 Widget Factory registry 是不同路径。仅添加 catalog 条目会与实际导出身份不匹配，不能宣称这些组件已在布局设计器独立可用。

## 建议平台后续公共任务（未实现）

1. Widget instance schema / selected component identity：统一 `package + component + instance_id`，兼容原 `zero3-ui:<id>`；将签名 catalog、布局 validator、loader 和 Web designer 连接，允许不同 Widget Factory 使用独立签名 Schema。
2. Native widget binding / history host：以现有 Resource/History/UI-owner 生命周期为基础，提供有界字段读取、历史查询和实例配置访问，避免插件直接访问 Core 或网络。保留旧 ABI 并提供新 opt-in 版本。
3. 公共组件选择器：基于签名 Factory Catalog，显示 chart 类型、资源类型、字段选择、属性/颜色、大小，并复用已有布局持久化和强版本控制。
4. 公共预览渲染器：增加受限的声明式 chart preview kind、数据绑定和历史断点；不在 Web 进程执行 LVGL `.so`。任意原生图形仍明确标记为示意而非像素等价。
5. 通过平台 ABI 和产品验收后再把当前六种渲染模式拆成可独立放置的 Line/Bar/Area/Scatter/Gauge/Ring 工厂，增加 Metric/Progress/Table，而不是为此恢复单独 Web 插件。

此计划不需要 multi-module package 格式改造。对 A66 的判断来自上述实际源码，尚未实现 A67 平台改造。
