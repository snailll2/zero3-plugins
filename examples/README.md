# 插件源码示例

本目录是已发布插件（`packages/<platform>/` 里的 `.z3pkg`）对应的**真实源码**，
与源码仓 [snailll2/z3](https://github.com/snailll2/z3) `main` 分支的 `plugins/`
保持同步（每次发布随包更新）。

| 目录 | 插件 | 版本 | 平台 | 说明 |
| --- | --- | --- | --- | --- |
| [`saver-clock/`](saver-clock/) | saver-clock | 1.0.2 | zero3 | **屏保**插件：saver-factory 画布上的时钟+天气屏保（数据来自 HA 传感器），演示 ui_extension saver 接口 |
| [`entity-ui/`](entity-ui/) | entity-ui | 1.1.20 | zero3 / zero3s / moore4c / z6 / android720 | **实体富卡片**渲染引擎：卡片模板、freelayout 布局、HA 投影适配，最大的 widget-factory 插件 |
| [`entity-ui-ring/`](entity-ui-ring/) | entity-ui-ring | 1.0.2 | zero3 / zero3s / moore4c | 环形仪表卡片：与 entity-ui 共存的第二个 widget-factory，演示多插件共存 |
| [`demo-entities/`](demo-entities/) | demo-entities | 0.1.3 | zero3 / zero3s / moore4c / android720 | **演示实体**插件：发布 20 个演示实体并生成漂移数据，最小 process 插件模板 |
| [`monitoring-dashboard-ui/`](monitoring-dashboard-ui/) | monitoring-dashboard-ui | 2.7.5 | zero3 / zero3s / z6 | **监控 UI**：系统负载/内存/磁盘图表卡片，原生 UI 模块插件 |
| [`ai-plan-ui/`](ai-plan-ui/) | ai-plan-ui | 0.18.4 | zero3 | **AI 计划卡片**（UI 端）：widget-factory 卡片 + 中文渲染（weak extern CJK 字体回退） |
| [`ai-plan-data/`](ai-plan-data/) | ai-plan-data | 0.18.2 | zero3 | **AI 计划数据**（数据端）：计划存储与任务数据 worker |

其他入门示例（最小 process/资源插件）见源码仓 `plugins/examples/` 与
`docs/plugin-dev/`（含 saver-clock 的开发文档）。

## 构建

插件从导出的 SDK 构建（`sdk/archives/` 里的版本与各插件发布时使用的 SDK 对齐，
当前 `1.14.11`）。SDK 归档解压后就是源码仓的 `sdk/` 布局：

```sh
# 布局：示例目录与 sdk/ 同父目录（与 zero3 源码仓 plugins/<id> + sdk/ 一致）
unzip sdk/archives/1.14.11.zip -d ~/zero3-sdk
cp -r examples/demo-entities ~/zero3-sdk/plugins/
cd ~/zero3-sdk
python3 sdk/tools/z3 validate --project plugins/demo-entities
python3 sdk/tools/z3 package --project plugins/demo-entities --target zero3 --sign-key <你的私钥>
```

- `--target` 取值见各插件 `plugin.json` 的 `platforms`；安装包架构必须与设备匹配。
- 签名：设备只信任已配置的发布者公钥（出厂内置 / 设置页导入）；未签名包安装时
  需要在 Web 里显式确认。
- 更多开发文档（13 篇）与最小示例也在 SDK 归档的 `docs/plugin-dev/` 里。
