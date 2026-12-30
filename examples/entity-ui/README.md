# Entity UI（实体组件 UI，原名 FreeLayout）UI extension (R100-A28)

2026-12-18 改名：包 id `freelayout` → `entity-ui`，显示名「自由布局」→「实体组件 UI」；目录 `plugins/freelayout` → `plugins/entity-ui`。宿主 ABI tag `zero3-freelayout-host-v1` 与内部 C 符号保持不变（ai-plan-ui 等模块共用该 tag）。

Entity UI now has a signed, independently installable **native UI factory module**.
The original ZERO3 card model, LVGL renderer, theme, assets and Workspace remain the
authoritative implementation; this change adds a dynamic package boundary around
the 25 Resource/Action card factories without replacing the renderer or layout engine.

## Runtime ownership

| Part | Owner / loading mode |
|---|---|
| Workspace composition, page/detail/sensor/shortcut lifecycle | Shared `framework/ports/lvgl9/workspace/ui_workspace.c` host |
| Card model, templates and free-layout geometry | Plugin source under `src/` (including `entity_card_templates.c`) |
| LVGL card renderer, theme and fan asset | Compiled into the signed `entity-ui` `.z3pkg` module (and host test libraries) |
| 25 Resource/Action factory descriptors and callbacks | Signed `entity-ui` `.z3pkg`, loaded with `dlopen` |
| Fonts, semantic icon artwork and theme colors | Host-provided through `z3_widget_visuals` (`z3_widget_font` / `z3_widget_icon`) and `z3_widget_set_theme` |
| LVGL instance, UI Bridge, Runtime, Web, persistence | Platform host |
| Package signature, upgrade, rollback, removal | Existing `zero3-pkg` package manager |

The package module exports `z3_ui_factory_entry()` and enumerates the 25
`z3_widget_factory` descriptors. It requires host ABI `zero3-freelayout-host-v1`.
This ABI tag must be bumped whenever the exported ZERO3 renderer or adapter-facing
host contract changes incompatibly.

## SDK and package boundary

- Public descriptor: `sdk/include/z3/ui_factory_plugin.h`.
- Public widget contract: `sdk/include/z3/widget_factory.h`.
- Host loader: `framework/ports/linux/package/ui_factory_module.{h,c}`.
- Manifest: `manifest.json` (`runtime=native-ui`, `protocol=z3-ui-native-v1`,
  `ui_extension=widget-factory`).
- Module target: `z3_freelayout_ui_module` (`freelayout-ui.so`).

The host verifies the installed package signature and protocol before `dlopen`,
then checks package ID, descriptor ABI/size, required host ABI and every factory
descriptor before registration. `z3_widgets_unregister()` refuses to remove a
factory while an instance is mounted. `z3_ui_factory_module_unload()` preflights
all active references and only calls `dlclose()` after the factories are safely
unregistered.

## Startup and compatibility

At startup `zero3-ui` and the experimental `zero3-panel` first try to load the
signed installed `freelayout` package. If it is not installed, they retain the
R100-A27 built-in registration fallback for migration compatibility. Set
`Z3_FREELAYOUT_REQUIRE_PACKAGE=1` in production to fail closed when the package
is absent. A present but invalid, unsigned or ABI-incompatible package always
fails closed; it never silently falls back to built-in code.

Shutdown order is mandatory:

1. Destroy the FreeLayout Workspace (all LVGL card instances unmount).
2. Unload the factory module (active-reference guard must pass).
3. Destroy the widget registry with `z3_widgets_destroy_checked()`.

## Build, sign and install

```sh
cmake --build build --target z3_freelayout_ui_module

python3 sdk/tools/build-plugin-package.py freelayout 1.0.0 \
  build/plugins/freelayout/freelayout-ui.so dist/freelayout-1.0.0.z3pkg \
  --manifest plugins/freelayout/manifest.json \
  --sign-key /secure/publisher-private.pem

zero3-pkg /run/zero3/gate /data/zero3/packages install \
  /absolute/path/freelayout-1.0.0.z3pkg
```

Upgrade uses the same `install` operation with a higher version. Rollback and
uninstall use:

```sh
zero3-pkg /run/zero3/gate /data/zero3/packages rollback freelayout
zero3-pkg /run/zero3/gate /data/zero3/packages remove freelayout
```

Package changes are maintenance-gate operations. Stop the UI host before
installing, upgrading, rolling back or removing the package; this is not a
live hot-swap mechanism. The publisher private key is never included in source
or firmware artifacts.

## Security and compatibility limits

A native UI module executes in the UI process with the process' privileges.
Signature verification establishes publisher trust; it is **not a sandbox**.
Only install packages from trusted publishers. The module shares the host LVGL
runtime and the ZERO3 renderer host ABI; it is not a generic plugin for arbitrary
LVGL firmware.

## Verification

- Generic signed UI factory module lifecycle: install, tamper rejection,
  host-ABI mismatch, active-instance unload guard, upgrade, rollback, remove.
- Actual FreeLayout signed package: 25 factory descriptors loaded and unloaded.
- Existing ZERO3 card, Workspace and background-pixel tests remain passing.
- `zero3-ui` and `zero3-panel` source syntax checks passed.
- Full product executable link, ARM cross-build and device acceptance remain
  separate gates.

## A35 Runtime entity discovery (Web designer)

Open the existing entity component picker and filter by integration/owner, e.g. BLE or Zigbee. `生成未绑定卡片` previews the number of eligible unbound entities that fit the current screen and confirms before adding. Uses standard FreeLayout entity cards, exact Runtime IDs (including named endpoints), first-fit free cells, current-screen deduplication and the existing 24-card cap. Unsupported and unavailable entities are skipped in bulk; a user may explicitly add or rebind an individual unavailable entity. Existing geometry and draft metadata are preserved, no automatic grid expansion or device write. Save through the existing revision-checked layout flow. Catalog quality is not live state. Browser/physical rendering has not been verified in this phase.

## R100-A46 dual setpoints and color binding

The adapter recognizes `target_low` / `target_high` stepper elements, with
`target_temperature_low` / `target_temperature_high`, independent
`heating_temperature_step` / `cooling_temperature_step` fields, and
`set_heating_temperature` / `set_cooling_temperature` actions. A dock-enabled
climate template containing a single `target` stepper is expanded in memory
only when both independent actions exist and the single setpoint action does
not exist. Explicit dual elements and undocked custom layouts are not rewritten.
The dual rows require adequate space; no new temperature is assumed if a
reading or step is absent. The original single-target path remains available.
The `saturation` slider ID binds to `set_saturation`; add it explicitly to a
light layout with the existing slider element grammar. RGB/XY/HS compound
inputs are supported in the common Web Resource controls, not native LVGL
compound color widgets. The server remains authoritative for device ranges.
The updated adapter and renderer should be rebuilt together; this release
contains no replacement signed FreeLayout UI module or ARM firmware.

Functional host fixture (real Full LVGL shared library, default font instead
of unavailable generated Editor assets; not a visual acceptance test):

```
sh plugins/freelayout/tests/run-advanced-host.sh /path/to/FullLVGLSDK /path/to/zero3/app
```

### R100-A47 advanced colour control

A light template can opt in to the combination editor by adding the canonical
`{"id":"color","type":"color","x":1,"y":6,"w":8,"h":3}` element (or a
`button` with ID `color`). The Studio palette creates that exact ID on click
or drop; duplicate advanced controls are rejected. No default template or
saved layout is silently rewritten. The Core, Web and UI all use the same
`z3_freelayout_model` parser/layout implementation. The colour control is shown
only for a live light with a string-valued `set_color_hs`, `set_color_xy` or
`set_color_rgb` action. Its dialog edits a draft and invokes a single action
on Apply. HS and XY use observed values when available; RGB channels start
unknown. XY editing uses four decimal places and downstream device-specific
range/step validation remains authoritative. A successful invocation is
acceptance only, not a physical state acknowledgement. Drafts are discarded
when the mode changes or the rendered revision changes, when the card is
hidden, or when the dialog is cancelled/unmounted. Production uses the
existing revision-aware widget binding. The host fixture also tests a real
`dlopen` of the factory module, not just the static adapter.

Host verification (requires actual Full LVGL SDK and original ZERO3 App headers):

```sh
sh plugins/freelayout/tests/run-advanced-host.sh /path/to/full-lvgl-sdk /path/to/app
```

The fixture font declarations are test-only, not production Editor assets.

### R100-A51 borrowed Workspace chrome

The native v2 layout now accepts optional boolean fields on each screen:
`statusbar_visible` and `navigation_visible`. Omitted fields default to true;
older editor writes preserve stored values by screen ID. The updated Web
editor writes both booleans explicitly, supports preview/undo, and warns that
hiding navigation requires a separate physical-key or Web recovery path.
Existing statusbar item settings are independent and are not erased.

`workspace_chrome.c` uses the public SDK 1.4 Workspace planner and the
original Editor slot geometry. `workspace_chrome_lvgl.c` borrows the three
existing sibling slots, preserves the original margins and children, and
reclaims a hidden strip. The Workspace builds its staged card page using the
new content size; if page creation fails it attempts to restore the previous
slot geometry. With both flags true the original geometry is unchanged.
No reparenting, extra daemon, or new endpoint is introduced. Unsupported
parent/layout geometry rejects visibility changes rather than guessing.

This is not a signed Region Factory migration. The original statusbar
children and nav rendering code remain in use. The host test uses real
LVGL 9.6 with slots based on the original ZERO3 XML, not the unavailable full
Editor-generated screen or product UI executable. To reproduce:

```
Z3_FULL_LVGL_SDK=/path/to/full-lvgl-sdk sh plugins/freelayout/tests/run-workspace-chrome-host.sh
```

### R100-A52 — borrowed chrome components

`navigation_region.c` owns navigation children and callbacks; `statusbar_region.c`
owns sensor binding state and updates only within the borrowed status slot. The
Workspace provides callbacks, fonts, image resources, theme and subjects; no
new daemon or protocol is required. Destruction releases the status subscriptions
and navigation children before Workspace storage is freed. Auto-selection losing
its binding clears the displayed value and unit instead of retaining stale data.
The Editor still owns the status objects and both region containers. These are
product-local C components, not separately installable signed Region factories;
A50 public SDK 1.4.0 and A51 layout schema remain unchanged. Run the real LVGL
component fixture using `Z3_FULL_LVGL_SDK` with
`tests/run-chrome-regions-host.sh`. The borrowed ZERO3 UI headers are owned by
this plugin's `include/` directory. The fixture uses default fonts and synthetic
resource snapshots, not the generated production Editor assets.

## A54: optional signed page content Region

The shared Workspace source used by `zero3-ui` and `zero3-panel` now stages an
explicit `content_region` from a screen's version-2 layout JSON. It reuses the
public Region loader, a private registry per staged page and the existing
verified native UI package store. The card array remains intact and becomes
active again when `content_region` is explicitly set to `null`. Default pages
are unchanged. See `sdk/docs/region-plugin.md` for the exact shared LVGL Build
ID host contract, rollback behavior, checked removal and configuration examples.
This candidate does not replace the Editor-bound status/navigation components.

## A58: built-in Navigation Region Factory

`navigation_view.c` adapts the existing navigation renderer to the public
Workspace Region Factory. The original Editor rail remains a borrowed
geometry slot. The built-in `navigation.default` factory owns its child tree,
with a transparent staging parent; the old view is destroyed only after the
replacement mounts. The child viewport tracks the rail size, and supports
vertical scrolling when there are more pages than fit. The existing page,
settings, plugins and language callbacks are reused. Page button clicks now
queue a request in Workspace; the owner pump switches pages after the LVGL
callback returns. The StatusBar still uses Editor-provided named controls.
Neither component requires an additional process. This is not an independent
signed Navigation package, and does not change the public SDK or JSON schema.
The real LVGL fixture covers the built-in factory, invalid-input preservation,
resize, button callbacks, locale and teardown. Full product linking still
requires the generated Editor resources.
