# Monitoring Dashboard data-source contract

## Boundary

Monitoring Dashboard is a consumer UI plugin. It does not connect directly to HWiNFO, LibreHardwareMonitor, Netdata, Prometheus, Zabbix or SNMP endpoints. A separate Data Source Connector / Resource Provider owns credentials, network access, polling, reconnect, normalization and Resource publication. The dashboard reads only the Zero3 Resource and Resource History interfaces.

## Native UI binding model

Since 2.4 one native card is one chart. The Full LVGL ABI v2 descriptor declares three `sensor` Resource slots and the signed preview sets `min_resources: 1`, so only slot 0 has to be bound:

| Slot | Role |
|---:|---|
| 0 | primary series Resource; always bound |
| 1, 2 | optional Resources for overlay series |

Bind slot 0 alone as a bare ID, or `z3-bind:id0|id1|id2` and drop optional slots from the end only (never in between). Every bound Resource must have type `sensor`. Use stable IDs per host and metric group, for example `computer.gaming-pc.cpu`. A Resource may carry several numeric fields. The primary series always reads slot 0; each overlay series picks a field and a slot through `overlay_slots` (first overlay slot + 3 × second overlay slot). At most three series and two recognized units per chart; gauges and rings draw the primary series only. An unbound optional slot never shifts the other slots or synthesizes values. The four-slot single-chart model is the 1.3 contract and remains below for history only.

## Resource shape

The following is a contract example, not a literal HTTP request. `quality=1` means valid in the current SDK quality enum; `field_types` uses `Z3_V_REAL=3` and `Z3_V_STRING=4`. Resource IDs, owners and revisions must be supplied by the provider.

```json
{
  "id": "computer.gaming-pc.cpu",
  "owner": "org.zero3.hwinfobridge",
  "type": "sensor",
  "name": "CPU",
  "quality": 1,
  "revision": 101,
  "fields": {
    "usage_percent": 38.4,
    "temperature_c": 56.2,
    "frequency_mhz": 4200.0
  },
  "field_types": {
    "usage_percent": 3,
    "temperature_c": 3,
    "frequency_mhz": 3
  },
  "actions": []
}
```

For GPU, Memory and Network, publish analogous Resources. Include a numeric `revision` that increases when the Resource changes. A provider must publish `quality=stale` / `unavailable` when disconnected; it must not keep stale numbers marked valid.

## Units

The native widget infers units from field suffixes before using the Resource-level `unit` string. Supported suffixes are `_percent` (`%`), `_temperature_c` / `_c` (`°C`), `_mhz` (`MHz`), `_ghz` (`GHz`), `_mbps` (`Mbps`), `_w` (`W`), `_rpm` (`RPM`), `_ms` (`ms`) and `_bytes` (`B`). Use unambiguous field names. If a field has no recognized suffix, publish `unit` as a string field.

## History

The Core Resource History Service must record the selected numeric field. The UI asks `history_read(slot, field, capacity, ...)` for at most 120 samples. Missing history is displayed as `Field not recorded` or `History recorder disabled`; the UI does not fabricate a trend. Samples marked invalid, stale, or from a new session create chart gaps.

## Connector patterns

- **HWiNFO**: a Windows-side bridge reads the supported HWiNFO shared-memory sensor interface and publishes normalized Resources to Zero3. Do not assume a universal REST API exists.
- **LibreHardwareMonitor**: use its supported local library / web-server interface through a connector running on the Windows host; publish the same Resource shape.
- **Netdata**: a connector queries the Netdata HTTP API and maps charts/dimensions to numeric Resource fields.
- **Prometheus**: a connector queries the Prometheus HTTP API and maps selected time series to Resources. Avoid querying Prometheus from the LVGL process.
- **Zabbix**: use its API and map host/item identity to stable Resource IDs.

Connectors should implement bounded polling, exponential reconnect, TLS/authentication where supported, credential storage in the connector's secret store, and data-quality propagation. The Dashboard must never receive API tokens or direct upstream credentials.

## Home layout binding

A native card binds one required `sensor` Resource ID, or `z3-bind:id0|id1|id2` with up to two optional further IDs. See `examples/resource-bindings.json`. Instance overrides configure field, overlays, chart type, axis ranges, thresholds and time window. There is no companion Web worker. The existing Zero3 layout designer owns the saved instance via `options.plugin_config`.


## Native multi-series fields (Dashboard UI 1.3, historical)

The rest of this section describes the retired four-slot V1 cards. 2.5.0 rejects them; split them offline with `tools/split_v1_component.py` before upgrading.

Each native metric slot can now request up to three numeric fields from its single bound Resource by setting the corresponding `metricN_field` instance value to a comma-separated list. Example: `usage_percent,core0_percent,core1_percent`. The first field is used for the current-value card; all fields are queried independently through `history_read(slot, field, ...)` and drawn as separate colored series in the detail chart. The field list is limited by the 255-byte instance text setting and each field name must be a safe identifier (`A-Z`, `a-z`, `0-9`, `_`, `-`, `.`). Duplicate fields are ignored.

All series in one chart share a single Y axis and common range. Additional series are accepted only if their recognized field-suffix units match the first series. Unknown-unit additional series and different-unit series are ignored. Do not combine units or incompatible scales (for example °C and W) on one chart. For GPU temperature + power, use two metric slots/cards or a future dual-axis plot implementation. Each series is bounded to 120 samples. A missing or disabled history series is shown as a gap; the plugin does not synthesize data.
