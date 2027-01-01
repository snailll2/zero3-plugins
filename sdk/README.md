# Zero3 插件开发 SDK

SDK 2.0 支持纯前端、纯后端及混合多文件包。详见 SDK 内的 `docs/PluginBundle.md`，设备需支持 `bundle_v1`。
本目录提供 Zero3 插件开发 SDK 的索引入口。SDK 归档直接提交在本仓库 `sdk/archives/<版本>/`，
最新版本与校验信息记录在 [`latest.json`](latest.json)。

## 签名与包格式

普通 `service` 和 `settings` 示例可直接使用 `python3 "$cli" package --target zero3` 构建未签名离线包。设备会检查摘要，并在安装前要求确认。商店索引只接收签名包。签名失败不能降级为未签名安装。

多文件包需要设备声明 `bundle_v1`。已发布的 2.0.0 工具要求多文件包签名。下载后先读 `README.md`、`docs/PluginBundle.md` 和 `docs/plugin-dev/README.md`。

## 获取 SDK

从 `sdk/latest.json` 读取 `version` 与 `files`，下载基础 SDK 和目标平台扩展：

- `Zero3-Plugin-SDK-<版本>.zip`：基础 SDK（头文件、运行库源码、`tools/z3`、`schemas/`、
  `cmake/`、示例、接口文档与 `plugin-dev` 开发文档/示例）。
- `Zero3-Plugin-SDK-<版本>-zero3-linux-arm.zip`：Zero3 / Zero3S（Cortex-A7 softfp）扩展。
- `Zero3-Plugin-SDK-<版本>-z6-linux-arm.zip`：Z6（ARMv5TE musl softfp）扩展。
- `Zero3-Plugin-SDK-<版本>-linux-aarch64.zip`：Linux AArch64 开发容器扩展。
- `Zero3-Plugin-SDK-<版本>-moore4c-linux-arm.zip`：Moore 4c（ARMv7 hard-float）Full LVGL 扩展。
- `Zero3-Plugin-SDK-<版本>-android720.zip`：Android 目标扩展。

归档路径：`sdk/archives/<版本>/`（raw：https://raw.githubusercontent.com/snailll2/zero3-plugins/main/sdk/archives/<版本>/）

## 解压与使用

把基础 SDK 与目标平台扩展解压到同一父目录，得到 `Zero3-Plugin-SDK/`：

```sh
unzip Zero3-Plugin-SDK-<版本>.zip
unzip Zero3-Plugin-SDK-<版本>-zero3-linux-arm.zip
cd Zero3-Plugin-SDK
```

然后：

```sh
python3 tools/z3 create my-plugin --type service
cd my-plugin
python3 ../tools/z3 validate
python3 ../tools/z3 package --target zero3
# 如需发布签名包，改用下面的命令
# python3 ../tools/z3 package --target zero3 --sign-key "$SIGN_KEY"
```

- `docs/plugin-dev/` 是完整的插件开发文档（教程、类型、设置、Web、原生 UI、打包、安装、发布清单）。
- `examples/` 包含 SDK 自带示例；`docs/plugin-dev/examples/` 包含文档配套示例（含 `saver-clock` 等）。
- `scripts/check-developer-workflow.py --target zero3` 可在独立 SDK 目录中跑一遍开发流程自检。
- 需要目标平台预编译库/LVGL 时，必须同时解压对应的目标扩展 ZIP；版本需与基础 SDK 匹配。
- 插件签名私钥由发布者自行保管，不要提交到本仓库。

发布版本以 [latest.json](latest.json) 和对应目录的 SHA256SUMS 为准。
