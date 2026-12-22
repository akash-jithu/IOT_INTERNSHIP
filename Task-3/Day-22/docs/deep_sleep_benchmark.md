# Deep Sleep Cycle & Active Window Benchmark

Measures the wake-connect-publish-sleep cycle of `bench-ZEL-RSKR3` (`fw_version: "1.0.0"`, `ENABLE_DEEP_SLEEP = 1`, `sample_interval_s = 60`).

## Target Timing Budget (`60 s` Cycle)

| Phase | Target Duration | Notes |
|---|---|---|
| Boot + DHT11 stabilization | `~1.2 s` | Hardware minimum warm-up after deep sleep |
| Wi-Fi STA connect | `~1.5 – 3.0 s` | Uses NVS `wifi_ssid` / `wifi_pass` |
| Time check (RTC vs. NTP) | `~0.1 s` (warm) / `~1.5 s` (cold boot #1) | RTC preserves UTC across deep sleep |
| MQTT connect + telemetry + diag publish | `~0.4 – 0.8 s` | `IotLabMqttTransport` (plus `~1.3 s` if `NEXFORZ_PLATFORM=1`) |
| QoS 1 command listen window | `1.0 s` | Catches remote `set_interval` / `get_status` before sleep |
| **Total Active Window** | **`< 10.0 s`** (`~4.5 – 6.5 s` typical) | Logged in `[DIAG] active_ms` & `[SLEEP]` |
| **Deep Sleep Duration** | **`~53 – 55 s`** | Auto-adjusted to `sample_interval_s - active_ms` |

## Measured Wake Cycles (`2026-12-22`)

| Boot # | Active Window (`active_ms`) | Deep Sleep Set (ms) | RSSI (dBm) | Free Heap (B) | Min Free Heap (B) | Verdict (`< 10,000 ms`) |
|---|---|---|---|---|---|---|
| Boot #1 (cold NTP) | `<FILL_FROM_LOG>` | `<FILL_FROM_LOG>` | `<FILL>` | `<FILL>` | `<FILL>` | [ ] Pass |
| **Boot #2 (warm RTC)** | **`4,796 ms`** *(+ `1,000 ms` cmd listen ≈ `5.8 s`)* | **`~54,200 ms`** | **`-24 dBm`** | **`203,632 B`** | **`140,924 B`** | **[x] Pass** |
| Boot #3 (warm RTC) | `<FILL_FROM_LOG>` | `<FILL_FROM_LOG>` | `<FILL>` | `<FILL>` | `<FILL>` | [ ] Pass |

## Debug & OTA Safety Rule

- Keep `#define ENABLE_DEEP_SLEEP 0` during USB bench debugging, Serial CLI (`dump_config`), and `ArduinoOTA` flashes so the node stays continuously reachable on the LAN.
