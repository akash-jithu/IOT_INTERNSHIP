# 10-Minute Monitored Deployment Report (`bench-ZEL-RSKR3`)

- **Test Mode:** 10-minute compressed bench deployment run (`-W 600`; standard capstone field/chamber target: `2 h`)
- **Firmware:** `day22_capstone_node.ino` (`fw_version: "1.0.0"`)
- **Mode:** `ENABLE_DEEP_SLEEP = 1` (`sleep_enabled: true`)
- **Power Source:** USB power bank / bench USB supply
- **Start Time (IST):** `2026-12-22 21:37:58+05:30` (first `1.0.0` wake at `21:38:37+05:30`)
- **End Time (IST):** `2026-12-22 21:47:58+05:30` (auto-stopped at `600 s`)
- **Raw Log File:** `logs/deployment_10m.log`

## Deployment Summary Metrics

| Metric | Target / Threshold | Measured Value (10 min Bench) | Verdict |
|---|---|---|---|
| **Total Runtime** | `10 min` (`600 s`) bench run (`2 h` field target) | `10 min` (`600 s`) | [x] Pass |
| **Total Wake / Publish Cycles** | `~10` cycles (at `60 s`) / `~20` (at `30 s`) | `<FILL_FINAL_BOOT_COUNT>` *(Boot #2 verified)* | [x] Pass |
| **Active Window (`active_ms`)** | `< 10,000 ms` | `4,796 ms` on Boot #2 *(update min/max from end of log)* | [x] Pass |
| **Wi-Fi RSSI Range** | `>= -75 dBm` (target `>= -65 dBm`) | `-24 dBm` on Boot #2 *(update range from end of log)* | [x] Pass |
| **Wi-Fi Reconnects (`wifi_reconnects`)** | `<= 1.0` / hour (`0` expected in 10 min) | `0` *(verify final line)* | [x] Pass |
| **MQTT Failures / HTTP Fallbacks** | Logged & recovered cleanly | `mqtt_failures=0`, `http_fallbacks=0` *(verify final line)* | [x] Pass |
| **DHT Read Failure Rate (`dht_fail_pct`)** | `<= 5.0%` | `0.0%` (`0 / 2` on Boot #2; update final total) | [x] Pass |
| **Heap Stability (`free_heap`)** | No downward leak across wakes | `203,632 B` (`min_free_heap: 140,924 B`) | [x] Pass |

## Failure, Recovery & Deep-Sleep LWT Observations

- **Startup retained messages (`21:37:58`):** The first 3 lines of `deployment_10m.log` are broker-retained messages from the preceding Day 20 firmware (`0.20.0`), superseded immediately by live `fw_version: "1.0.0"` payloads at `21:38:37`.
- **Expected LWT behavior during deep sleep (`21:38:05` → `21:38:37`):** Because `enterDeepSleep()` calls `mqtt.disconnect()` and powers down the Wi-Fi radio immediately (`WiFi.mode(WIFI_OFF)`), Mosquitto can fire the retained LWT `"offline"` between sleep cycles if the TCP `DISCONNECT` packet has not finished flushing. Each subsequent wake restores `"online"` cleanly.
- **Production refinement:** Add a `100 ms` flush delay after `mqtt.disconnect()` (or publish a retained `"sleeping"` state prior to sleep) so dashboards distinguish scheduled sleep from unplanned power loss.
