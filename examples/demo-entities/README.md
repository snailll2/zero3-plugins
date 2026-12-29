# demo-entities（演示实体）

SDK v2 process 插件（`z3-config-v1`）。发布约 18 个多域测试实体（light / switch /
cover / climate / fan / sensor / binary_sensor / lock / media_player），并在 tick
上生成变化数据：传感器正弦漂移、门窗人体按时间规律开合；开关、灯、窗帘、空调、
风扇、门锁、媒体在 `invoke` 时更新状态，`tick` 里发布并完成任务。

用途：首次安装的默认布局（`framework/ports/linux/runtime/documents/seed_layout.c`
生成的 seed 文档）把这些实体作为测试卡片的数据源；也可用于开发机验证卡片渲染。

要点：

- 实体 id 前缀 = 包 ID（`demo-entities.*`），域由 resource `type` 决定；
- 字段/动作名与 `plugins/homeassistant/vendor/bridge/bridge_v2.c` 的投影约定一致
  （`power`/`brightness`/`position`/`target_temperature`/`fan_percent`/`value`+
  `unit`/`state_text`、`set_power`/`set_brightness`/`set_cover_position`/`stop_cover`/
  `set_temperature`/`set_hvac_mode`/`set_fan_percent`/`lock_action`/`play_pause`…），
  原生实体卡、entity-ui 富卡与 Web 按真实集成相同方式渲染；
- 设置 schema 的 `enabled` 默认 **true**（对「服务插件默认关闭」约定的有意偏离，
  目的是装包即出实体；core 启动 autostart 会直接 boot 它，无需用户配置）；
- 不做网络请求；tick 1000 ms；complete 一律经宿主回调（`Z3_TASK_SUCCEEDED`）。

开发机验证：

```sh
sh ~/.zcode/skills/zero3-plugin-dev/scripts/host-verify.sh plugins/demo-entities
sh ~/.zcode/skills/zero3-plugin-dev/scripts/pack.sh plugins/demo-entities 0.1.0
```
