# saver-clock — saver-factory 插件示例

屏保期由插件绘制全屏画布（数字时钟 + 日期，主题配色）。选择入口：工作台 → 屏保
选择列表（插件条目 = `saver-clock/clock`）；插件被卸载或加载失败时面板自动回退
数字时钟。契约与功耗约束见 `sdk/docs/ui-saver-plugin.md`。

构建（zero3 平台，armel）：

```sh
cmake -S . -B build -DZ3_FULL_SDK_DIR=<repo>/sdk/targets/zero3-linux-arm/full-lvgl \
      -DZ3_SDK_INCLUDE_DIR=<repo>/sdk/include \
      -DCMAKE_TOOLCHAIN_FILE=<repo>/sdk/cmake/zero3.cmake
cmake --build build
python3 <repo>/sdk/tools/package-native-ui.py --manifest manifest.json \
      --factory-catalog factory-catalog.json --elf build/saver-clock.so \
      --key <publisher.pem> --output saver-clock-1.0.0.z3pkg
```
