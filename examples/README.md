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

## 构建不依赖 Zero3 源码仓

只需要 SDK 两个压缩包（`sdk/archives/<版本>/` 下，当前 `1.14.11`，与各插件
发布时使用的 SDK 对齐）+ 目标平台的交叉编译器（zero3/zero3s/moore4c 用
`gcc-arm-linux-gnueabi[hf]`，z6 用 armv5 musl）+ 一个签名私钥：

```sh
# 1) 两个包解压到同一目录（自动合并为一个 SDK 树）
mkdir -p ~/zero3-sdk && cd ~/zero3-sdk
unzip Zero3-Plugin-SDK-1.14.11.zip                     # 基座：sdk/tools、cmake、include、docs…
unzip Zero3-Plugin-SDK-1.14.11-zero3-linux-arm.zip     # 目标扩展：targets/zero3-linux-arm（full-lvgl + 预编译库）

# 2) 插件目录放在 sdk/ 旁边（与源码仓 plugins/<id> + sdk/ 同布局）
cp -r examples/entity-ui plugins/

# 3) 在插件目录里校验 / 打包（SDK 按自身位置定位，无需源码仓）
cd plugins/entity-ui
python3 ../../sdk/tools/z3 validate
python3 ../../sdk/tools/z3 package --target zero3 --sign-key <你的私钥>
# 产物：.z3/zero3/entity-ui.z3pkg
```

- 2026-12-29 实测：`demo-entities`（process 插件）与 `entity-ui`（原生 UI 模块，
  full-lvgl）均在仅含 SDK 两包 + `gcc-arm-linux-gnueabi` 的干净容器里打包成功。
- `--target` 取值见各插件 `plugin.json` 的 `platforms`；安装包架构必须与设备匹配。
- 签名：设备只信任已配置的发布者公钥（出厂内置 / 设置页导入）；自签测试包安装时
  需在 Web 里显式确认。证书验证过的正式发布用发布者密钥。
- 更多开发文档（13 篇）与最小示例在 SDK 的 `docs/plugin-dev/` 里。
