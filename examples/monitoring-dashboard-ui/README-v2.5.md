# Monitoring Metric UI V2.5.0

Zero3 R100-A89 · Audio12 · Native UI SDK 1.14.11

## 本版功能

V2.5 在 V2.4 的跨 Resource、多序列、双 Y 轴基础上增加：

- 左右 Y 轴独立固定范围或自动范围。
- 主序列 warning / critical 阈值参考线。
- 当前主数值按阈值显示正常、警告、严重颜色。
- 5 分钟、15 分钟、1 小时、6 小时、24 小时历史窗口，以及全部可用历史。
- Web 设计器提供对应的实例属性控件和 SVG 只读预览。
- 无效的范围/阈值组合明确回退到自动范围、关闭阈值、全部可用历史，并显示配置错误提示。

## 实例配置

旧 V2.4 的 `schema_version: 2` 配置继续有效。新增字段均有兼容默认值：

| 字段 | 默认值 | 说明 |
|---|---|---|
| `time_window` | `0` | 0=全部可用历史；300/900/3600/21600/86400 秒 |
| `left_min` / `left_max` | `auto` | 左轴必须同时设为 `auto` 或两个有限数值且 min < max |
| `right_min` / `right_max` | `auto` | 右轴规则同左轴；无右轴时不使用 |
| `threshold_warning` | `off` | 主序列警告阈值 |
| `threshold_critical` | `off` | 主序列严重阈值；若警告阈值也启用，必须大于警告阈值 |

示例见 `examples/home-layout-advanced-chart.json`。`dual_axis` 仍控制是否允许第二种单位；最多三条序列、最多两种单位。阈值仅作用于主序列和左轴。仪表盘、环形图仍只绘制主字段；阈值可影响主值颜色，但不绘制趋势参考线。

时间窗口采用同一个全局时间截止点过滤所有绑定 Resource 的真实历史记录。历史 API 仍受 `history_points` 和平台保留量限制；时间窗口不会自动增加采样数量、补齐缺失样本或插值。实际可显示跨度由已记录数据决定。

## 平台 Schema 上限

本版新增 7 个实例字段，监控实例 Schema 共 19 字段。平台 `Z3_UI_INSTANCE_MAX_FIELDS` 从 12 提高到 20；普通插件全局 Settings 仍使用 `Z3_UI_SETTINGS_MAX_FIELDS=12`，两者上限独立。实例配置 JSON 仍受 4096 字节限制。签名包构建器、Core decoder、实例配置合并器及 Web draft validator 均采用相同的 20 字段实例上限。

## 构建和验证

- Host Full LVGL SDK：`tools/build-host-test.sh`
- Schema / 20 字段边界：`tools/validate-schemas.sh`
- Chromium Web 设计器：`python framework/tests/monitoring_metric_browser_test.py <screenshot.png>`
- ARM：`tools/build-target.sh`，必须提供匹配的 Buildroot toolchain、目标 Full LVGL SDK 和正式发布签名密钥。

本轮实际完成 Host LVGL 9.6 framebuffer 软件渲染、Chromium 实际 DOM/SVG 预览、Core Schema decoder/instance config 回归及签名包验签。Host 渲染测试的 ThorVG vector draw guard 仍会对矢量绘制调用直接失败，避免将缺失的 ThorVG 运行依赖伪装成成功。

## 部署注意

平台升级需要同步更新 Core UI instance schema decoder、Web compatibility `www` 文件和 Native UI 宿主，然后安装 V2.5.0 插件。只安装插件不能启用 19 字段 Schema 或新版 Web 控件。当前交付包为 x86_64 开发测试签名包，不是 ARM 生产包；请勿将测试发布者公钥用于量产信任库。
