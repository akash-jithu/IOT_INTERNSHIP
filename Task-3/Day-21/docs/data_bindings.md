#  Dashboard Widget Data Bindings & Refresh Strategy

Maps every UI widget in `wireframe/dashboard_wireframe.html` to either a live **MQTT-over-WebSocket** subscription (Mosquitto bridge) or a polled **Nexforz IoT Lab HTTP GET** endpoint. Endpoints marked **[PLACEHOLDER — NOT YET LIVE]** document the target `careers.nexforz.com` fleet API contract for future integration.

## Widget -> Data Source Mapping Table

| UI View | Widget | Data Source (MQTT Topic or HTTP Endpoint) | Transport & Refresh Strategy | Key Fields Bound | Status |
|---|---|---|---|---|---|
| **Fleet List** | Node rows (`node_id`, `fw_version`, `last_seen`) | `GET https://careers.nexforz.com/api/iot-lab/v1/fleet/nodes` | HTTP Poll (`15 s`) | `nodes[].node_id`, `fw_version`, `last_seen_ts` | **[PLACEHOLDER — NOT YET LIVE]** |
| **Fleet List & Detail** | Online / Offline badge (`LWT`) | `nexforz/polyhouse/{node_id}/status` (retained) | **MQTT over WebSocket** (instant push) | Payload `"online"` / `"offline"` | **Live (Day 12 / Day 20)** |
| **Fleet List & Detail** | Live Temp & RH KPI cards | `nexforz/polyhouse/{node_id}/telemetry` (or fallback `GET /api/iot-lab/v1/telemetry/latest`) | **MQTT WSS** (live) / HTTP Poll (`15 s`) | `sensors.temp_c`, `sensors.humidity_pct`, `ts` | **Live (Day 9 / Day 16 / Day 20)** |
| **Node Detail** | Health KPIs (`RSSI`, `free_heap`, `dht_fail_pct`) | `nexforz/polyhouse/{node_id}/diag` | **MQTT WSS** (live, every `30–60 s`) | `rssi_dbm`, `free_heap`, `wifi_reconnects`, `dht_fail_pct` | **Live (Day 20)** |
| **Node Detail** | 24 h Humidity Chart | `GET https://careers.nexforz.com/api/iot-lab/v1/telemetry/series?field=humidity_pct&limit=24` | HTTP Poll (`60 s` or on node select) | `series[].ts`, `series[].value` | **Live (Day 9)** |
| **Node Detail** | 24 h Temperature Chart | `GET https://careers.nexforz.com/api/iot-lab/v1/telemetry/series?field=temperature_c&limit=24` | HTTP Poll (`60 s` or on node select) | `series[].ts`, `series[].value` | **Live (Day 9)** |
| **Node Detail** | Command Buttons (`Set Interval`, `Get Status`) | Publish `nexforz/polyhouse/{node_id}/command` (QoS 1); listen `.../command/ack` | **MQTT WSS** (on click + ACK toast) | `command_id`, `cmd`, `value` -> `status`, `persisted` | **Live (Day 13 / Day 19)** |
| **Node Detail** | Export NVS JSON button | Serial `dump_config` snapshot or `GET /api/iot-lab/v1/nodes/{node_id}/config` | On-demand click | `config_version`, `sample_interval_s`, offsets | **[PLACEHOLDER — NOT YET LIVE]** |
| **Alerts Panel** | Active Alerts + Acknowledge button | Computed from `telemetry` + `status`; `POST /api/iot-lab/v1/alerts/{alert_id}/ack` | Live rule evaluation + HTTP POST on click | `alert_id`, `node_id`, `severity`, `acked_by` | **[PLACEHOLDER — NOT YET LIVE]** |

## Refresh Strategy Summary

- **MQTT over WebSocket (`WSS 443` / local `WS 9001`):** Used for LWT `online`/`offline` transitions, command ACKs, and live KPI cards so farm managers see power cuts or misting failures within seconds.
- **HTTP Polling (`15 s` for `/latest`, `60 s` for `/series`):** Acceptable for intern demos and historical 24 h charts via `careers.nexforz.com` with `X-Iot-Lab-Key` (never hardcode keys in browser JS—proxy through a backend session in production).
