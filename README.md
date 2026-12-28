# Zero3 Plugins

Zero3 插件商店的默认公共插件仓库。工作台插件中心 → 插件商店（离线安装页顶部「插件仓库（在线安装）」）默认指向本仓库：

```text
https://raw.githubusercontent.com/snailll2/zero3-plugins/main/catalog.json
```

商店在浏览器里直接读取 `catalog.json` 与 `.z3pkg`（设备本身不访问仓库地址），再走设备既有的上传 → 签名/架构/依赖校验 → 确认 → 提交维护任务流程。

## 目录结构

```text
catalog.json                        插件目录（商店读取的入口）
packages/<id>-<version>.z3pkg       已签名的插件包（多平台声明时留在根目录）
packages/<platform>/<id>-<version>.z3pkg  单平台二进制按平台分子目录（如 packages/nx5/）
descriptions.json                   id -> 说明文案（生成目录时并入每个条目的 description）
icons/<id>.svg                      插件图标（生成目录时并入每个条目的 icon，相对路径）
tools/generate-catalog.py           从 packages/ 递归重新生成 catalog.json
```

`catalog.json`：

```json
{
  "repo": "Zero3 Plugins",
  "generated": "2026-12-21T12:14:46Z",
  "packages": [
    {
      "id": "xiaozhi",
      "name": "小智语音",
      "description": "小智语音：面板麦克风/扬声器语音对话，MCP 工具控制实体池设备",
      "icon": "icons/xiaozhi.svg",
      "version": "0.1.4",
      "file": "packages/xiaozhi-0.1.4.z3pkg",
      "size": 1643002,
      "sha256": "…",
      "platforms": ["nx5"]
    }
  ]
}
```

- `file` 相对仓库根目录（`catalog.json` 所在目录）；商店用仓库基地址拼接下载。
- `description` / `icon` 可选：分别来自 `descriptions.json` 与 `icons/<id>.svg`，缺哪个字段商店就少显示哪项（图标回退到内置默认图形）。
- **多平台二进制**：同一插件 id 放多份包（每个平台一份，`packages/<platform>/` 子目录），生成器输出 `files` 映射 `平台 -> {file,size,sha256,version}`；商店按设备 `/api/version` 的 `platform` 选文件下载。单包插件保持旧式 `file`/`size`/`sha256`/`platforms` 字段，两种形态并存。同一平台出现多份包时保留版本最高的一份并在生成时报告。
- `platforms` 来自插件包内的 `Z3PLT001` 平台声明（缺省表示全平台）；商店据此标记「不兼容当前设备」并禁用安装。
- 包是已签名包（`Z3PKG003`，RSA-2048/3072/4096）：设备侧仍按本机受信发布者公钥校验签名，目录里的 `sha256` 仅作完整性参考。

## 商店的镜像 / 代理 / 自定义仓库

插件商店「仓库与镜像设置」里可以配置：

- **镜像地址**：官方仓库的镜像基地址（如 `https://cdn.jsdelivr.net/gh/snailll2/zero3-plugins@main/`）或完整 `catalog.json` 地址；商店优先从镜像读取官方仓库（目录与包文件都走镜像），失败时回退直连。
- **代理地址**：GitHub raw 地址的代理前缀（如 `https://gh-proxy.org/`），也可写成带 `{url}` 占位的地址（自动 URL 编码）；对官方仓库与自定义的 GitHub raw 仓库生效。
- **自定义插件仓库**：填写仓库名称（可选）与 `catalog.json` 地址（或目录地址，自动补 `catalog.json`）即可添加，列表里可切换「使用」或删除，配置保存在浏览器 localStorage。

任何遵循同样布局（`catalog.json` + 相对 `file` 的包文件、允许跨域 GET）的 HTTP(S) 仓库都可以作为自定义仓库；本地开发可用任意带 `Access-Control-Allow-Origin: *` 的静态服务器。

## 更新插件包

1. 用 SDK 2.0 为目标平台构建并签名插件包（每个包含 `plugin.json` 的插件目录执行 `z3 package --target zero3 --sign-key <publisher.pem>`——zero3/zero3s 用 `--target`，moore4c/z6 用 `--toolchain <文件>`，产物在 `.z3/<target>/<id>.z3pkg`）。源码仓的 GitHub Actions「Plugin store publish」workflow 会自动完成构建与本仓库提交：push 触发（`plugins/**`/`sdk/**` 变更，只构建受影响插件）或手动 dispatch 指定插件与平台。
2. 手动发布时把包放到 `packages/<平台>/<id>-<version>.z3pkg`（单平台声明自动归平台子目录；多平台声明的包放根目录），同一平台同一 `id` 只保留版本最高的一份（旧包移除或归档）。
3. 重新生成目录（保留原有按 id 记录的显示名与说明；也可用 `--names`/`--descriptions` 传入映射）。说明文案维护在 `descriptions.json`，图标放 `icons/<id>.svg`（与源码树 `plugins/<id>/icon.svg` 同源，打包进包内的图标由 `web/components.json` 的 `icon` 键声明）：

   ```sh
   python3 tools/generate-catalog.py
   ```

4. 确认包签名与设备受信发布者一致后再提交、推送；`main` 分支更新后 raw 地址即生效。

依赖：Python 3（脚本只用标准库）。重新生成时会校验包为 `Z3PKG003`、头长度/载荷/签名长度一致，并读取平台声明。

## 插件开发 SDK

插件开发 SDK 通过本仓库 Releases（`sdk-v<版本>`）发布，基础 SDK、各目标平台扩展 ZIP、
校验和与版本索引见 [`sdk/README.md`](sdk/README.md) 与 [`sdk/latest.json`](sdk/latest.json)。
SDK 包含公开头文件、运行库源码、`tools/z3` CLI、schema、示例以及完整插件开发文档。

## 安全

- 只发布由受信发布者私钥签名的包；私钥不要提交到仓库。
- 插件包是可执行代码。安装前设备会按本机 `.trusted-publisher.pem` 校验签名，签名不匹配或未签名的包会被拒绝。