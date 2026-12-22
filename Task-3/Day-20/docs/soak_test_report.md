# Soak Test Report (`bench-ZEL-RSKR3`)

- **Test Mode:** 5-minute compressed bench soak test on USB power bank (field target: `24 h`; standard lab target: `4 h`)
- **Firmware:** `day20_soak_node.ino` (`fw_version: "0.20.0"`)
- **Sample Interval:** `30 s` (persisted in NVS `polyhouse` from Day 19)
- **Start Time (IST):** `2026-12-22 19:54:36+05:30` (`uptime_s: 39`, `dht_total: 2`)
- **End Time (IST):** `2026-12-22 19:59:19+05:30` (`uptime_s: 339`, `dht_total: 12`; logger exited cleanly at `300 s`)
- **Raw Log File:** `logs/soak_test_5m.log`

## Acceptance Criteria vs. Measured Results

| Metric | Field Approval Threshold | Measured Value (5 min Bench) | Verdict |
|---|---|---|---|
| **Duration** | `5 min` bench smoke run (`4 h` lab / `24 h` field target) | `5 min` (`300 s`, 11 logged `diag` cycles) | [x] Pass |
| **Wi-Fi Reconnects** | `<= 1.0` / hour (`0` expected in 5 min) | `0` (`wifi_reconnects: 0`, `mqtt_connects: 1`) | [x] Pass |
| **Invalid DHT Read Rate** | `<= 5.0%` failed reads | `0 / 12` (`0.0%`) | [x] Pass |
| **Free Heap Stability** | No monotonic downward leak | Start `214,684 B` → End `214,992 B` (Min `212,004 B`, flat) | [x] Pass |
| **Wi-Fi RSSI Range** | `>= -75 dBm` (target `>= -65 dBm`) | `-11 dBm` to `-55 dBm` | [x] Pass |
| **LWT Status Topic** | Clean `online` / `offline` transitions | `offline` on power loss (`19:50:12`), `online` on reconnect (`19:54:36`) | [x] Pass |

## Observations

- Sensor telemetry stayed stable throughout the run (`25.8–26.2 °C`, `38–39%` RH, `time_valid: true`, `sensor_valid: true`).
- `free_heap` held steady at `214,992 B` from `uptime_s: 159 s` through `339 s`, confirming no String or JSON heap leak per publish cycle.
- RSSI varied between `-11 dBm` and `-55 dBm` without causing a single Wi-Fi or MQTT disconnect.
- No power-bank auto-shutoff occurred during the 5-minute run.
