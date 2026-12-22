# Task 3 — Day 22 Capstone: Live Polyhouse Edge Node (`bench-ZEL-RSKR3`)

Final integrated ESP32 production-edge firmware (`fw_version: "1.0.0"`) completing **Task 10 (WiFi Edge Nodes — Intermediate)**. Combines DHT11/DHT22 sensing with range validation, NVS schema-v2 configuration (`polyhouse`), NTP UTC timestamps, `SensorBundle` v1 JSON, `CloudTransport` abstraction (MQTT primary + CA-verified HTTPS fallback), QoS 1 idempotent remote commands, passworded `ArduinoOTA`, and `55 s` deep-sleep cycles with `< 10 s` active wake windows.

## Verified Capstone Highlights (`2026-12-22`)

- **Integrated Firmware (`fw_version: "1.0.0"`):** Successfully booted from NVS `polyhouse`, synced UTC (`2026-12-22T16:08:37Z`), read DHT11 (`24.1 °C`, `37%` RH, `sensor_valid: true`), and published via `IotLabMqttTransport`.
- **Deep Sleep Active Window (`< 10 s` target):** Verified **`4,796 ms`** (`4.8 s`) on `Boot #2` (`sleep_enabled: true`, `rssi_dbm: -24 dBm`, `free_heap: 203,632 B`, `min_free_heap: 140,924 B`).
- **Reliability Counters (`Boot #2`):** `wifi_reconnects: 0`, `mqtt_failures: 0`, `http_fallbacks: 0`, `dht_failed: 0 / 2` (`0.0%`).
- **Deployment Capture:** Logged via `mosquitto_sub -W 600` into `logs/deployment_10m.log` (10-minute compressed bench run; field target: `2 h`).

## Layered Firmware Architecture

```text
+-----------------------------------------------------------------------+
|  LAYER 6: SLEEP & POWER MANAGER                                       |
|  esp_sleep_enable_timer_wakeup (55 s sleep / 60 s cycle, <10 s wake)  |
|  RTC_DATA_ATTR soak counters | Disabled in USB/OTA debug mode         |
+-----------------------------------------------------------------------+
                                   ^
+-----------------------------------------------------------------------+
|  LAYER 5: CLOUD TRANSPORT ABSTRACTION (cloud_transport.h)             |
|  +------------------------------+  +-------------------------------+  |
|  | IotLabMqttTransport (Primary)|  | IotLabHttpsTransport (Backup) |  |
|  | PubSubClient + LWT + QoS1 Cmd|  | CA-verified HTTPS 443 POST    |  |
|  | nexforz/polyhouse/{id}/...   |  | [careers.nexforz.com/api/](https://careers.nexforz.com/api/)...   |  |
|  +------------------------------+  +-------------------------------+  |
+-----------------------------------------------------------------------+
                                   ^
+-----------------------------------------------------------------------+
|  LAYER 4: CONFIG & SECURITY (config_manager.h, ca_certs.h)            |
|  ESP32 Preferences NVS ('polyhouse', v2) | Redacted dump_config       |
|  5 s GPIO 0 Factory Reset | Fail-closed CA PEM & ArduinoOTA password  |
+-----------------------------------------------------------------------+
                                   ^
+-----------------------------------------------------------------------+
|  LAYER 3: TIME & PAYLOAD                                              |
|  NTP UTC Sync (RTC-preserved across sleep) -> SensorBundle v1 JSON    |
+-----------------------------------------------------------------------+
                                   ^
+-----------------------------------------------------------------------+
|  LAYER 2: SENSORS  ->  DHT11 (bench) / DHT22 (field) on GPIO 27       |
|                        NaN & bounds checks + NVS calibration offsets  |
+-----------------------------------------------------------------------+
                                   ^
+-----------------------------------------------------------------------+
|  LAYER 1: BOARD    ->  ESP32-WROOM-32 | Wi-Fi STA | Dual OTA Partition|
+-----------------------------------------------------------------------+
```

## Future Nexforz Platform Integration

Flip `#define NEXFORZ_PLATFORM 1` in `day22_capstone_node.ino` once `careers.nexforz.com` issues production device tokens. Because `IotLabMqttTransport` and `IotLabHttpsTransport` share the `CloudTransport` interface and identical `SensorBundle` v1 JSON payload, no sensor, NVS, or sleep code changes are required.

## Deliverables

- **Firmware (`firmware/`):** `day22_capstone_node.ino`, `cloud_transport.h`, `config_manager.h`, `ca_certs.h`, `secrets.example.h`
- **Documentation (`docs/`):**
  - `deep_sleep_benchmark.md` — Active wake window (`< 10 s`) & sleep-cycle timing table
  - `deployment_log_report.md` — 10-minute compressed deployment metrics (RSSI, heap, failures, LWT recovery)
  - `demo_script_10min.md` — 10-minute capstone presentation & live demo script
- **Logs (`logs/`):** `deployment_10m.log`
- **Captures (`images/`):** `capstone_serial_awake.png`, `capstone_deep_sleep.png`, `capstone_iot_lab_dashboard.png`, `capstone_demo_setup.jpg`

## Capstone Checklist

- [x] Single firmware builds with all modules integrated (`day22_capstone_node.ino`, `fw_version: "1.0.0"`)
- [x] `CloudTransport` abstraction wires `IotLabMqttTransport` + `IotLabHttpsTransport`
- [x] Deep sleep cycle measured; active window `< 10 s` verified (`4,796 ms` on `Boot #2`)
- [x] README includes layered architecture diagram & `NEXFORZ_PLATFORM` guide
- [x] 10 min compressed deployment log captured (`logs/deployment_10m.log`, `docs/deployment_log_report.md`)
- [x] Remote `set_interval` command screenshot saved (`images/capstone_serial_awake.png`)
- [x] Deep sleep Serial capture, IoT Lab dashboard, and physical demo setup photos saved in `images/`
- [x] 10 min capstone presentation delivered (`docs/demo_script_10min.md`)
