# Current release

See [V1.4 changes and verification](README-v1.4.md). The sections below describe original V1.3 behavior where not superseded.

# Monitoring Dashboard Native UI

A Zero3 native Widget plugin using Full LVGL ABI v2 (package version 1.4.0).

- Package ID: `monitoring-dashboard-ui`
- Runtime: `native-ui`
- Protocol: `z3-ui-native-v1` (7)
- ABI: `Z3N_ABI_FULL`
- Resource slots: four `sensor` Resources
- UI: compact card tree + independent detail tree
- History: persistent Resource History via `history_read`, maximum 120 points

## Chart type values

| Value | Type |
|---:|---|
| 0 | Line |
| 1 | Bar |
| 2 | Area |
| 3 | Scatter |
| 4 | Gauge |
| 5 | Ring |

In the detail view, line and bar use LVGL Chart; the card view draws compact plots using the same cached samples. Area uses filled LVGL triangles with a connected trend line; scatter uses custom LVGL draw events. Gauge and ring use LVGL Arc. Each metric has an independent chart type. A metric field override may contain up to three comma-separated field names (for example `usage_percent,core0_percent,core1_percent`) to render a multi-series chart from the same bound Resource slot. The first field remains the current-value display field; all configured fields are queried independently from Resource History and share a common Y range. This supports CPU per-core load, and network up/down where both fields use the same unit. Do not combine different units on one axis; dual-axis charts are not supported in this release. Resource field suffixes infer units (`_percent`, `_temperature_c`, `_mhz`, `_ghz`, `_mbps`, `_w`, `_rpm`, `_ms`, `_bytes`) before falling back to the Resource-level `unit` field.

## Build

```sh
cmake -S native-ui -B build/native-ui \
  -DZ3_FULL_LVGL_SDK_DIR=/path/to/exact/full-lvgl-sdk
cmake --build build/native-ui
```

Use only the Full LVGL SDK exported from the same target product build. The module links to `liblvgl.so.9`; it must not bundle a second LVGL library.

Package with the SDK packer and an offline publisher key:

```sh
python3 tools/package.py \
  --elf build/native-ui/monitoring-dashboard-ui.so \
  --key /secure/publisher-private.pem \
  --packer /path/to/Zero3-3.0-r100a66/sdk/tools/build-plugin-package.py \
  --output dist/monitoring-dashboard-ui-1.4.0.z3pkg
```

## Tests

- `tests/lvgl_smoke.c`: loads the built module and exercises create/configure/update/history/timer/render/destroy against the matching host LVGL shared library.
- `tests/schema_validate.c`: validates global and per-instance schemas with the Zero3 schema decoder.
- `tests/layout_validate.c`: validates the signed preview layout with the Zero3 layout parser and checks four-slot binding rules.
- `tests/package_contract_test.py`: verifies the signed package envelope, RSA signature, trailer metadata and slot/schema contracts.

Run schema/layout checks by setting `ZERO3_ROOT` to the matching Zero3 source and `YYJSON_DIR` to its yyjson source directory.

## Target build

See `../docs/BUILD_AND_INSTALL.md`. The checked-in `.z3pkg` is not part of this source directory; x86_64 test packages are under the root `dist/` directory.

## Resource adapter contract

The native widget binds exactly four `sensor` Resource slots. Slot order is CPU, GPU, Memory, Network. A data-source connector should publish stable per-device Resource IDs and numeric fields, with `name` and `unit` string metadata where useful. See `docs/DATA_SOURCE_CONTRACT.md` and `examples/resource-bindings.json`.

History is queried on the configured timer, initial update, configuration revision change or a selected field change. Ordinary Resource updates refresh current values without issuing four additional history queries, which limits load on the 128 MiB target.
