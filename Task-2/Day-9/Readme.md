# Task 2 — Day 9: Reading Nexforz IoT Lab (Latest & Series)

ESP32 read-path module that polls the Nexforz IoT Lab REST API using `X-Iot-Lab-Key`, parses live and historical telemetry with `ArduinoJson`, and evaluates a humidity-based irrigation rule.

## Deliverables

- **Read-API Firmware:** `firmware/day09_read_telemetry.ino` (`secrets.example.h` included; real `secrets.h` is Git-ignored)
- **Polling vs. MQTT Notes:** `docs/polling_vs_mqtt.md`
- **Verification Screenshots:** `images/api_explorer_day9.png`, `images/serial_day9.png`

## Configuration & Polling Interval

- **MCU:** ESP32-WROOM-32 Dev Module (`COM3`, `115200` baud)
- **Read Endpoints:**
  - `GET https://careers.nexforz.com/api/iot-lab/v1/telemetry/latest`
  - `GET https://careers.nexforz.com/api/iot-lab/v1/telemetry/series?field=temperature_c&limit=24`
- **Authentication:** `X-Iot-Lab-Key` header (same key used for ingest)
- **Polling Interval:** `30 seconds` (`POLL_INTERVAL = 30000` ms)
- **Irrigation Rule:** `humidity_pct < 60.0%` → `IRRIGATION STATE : ON`, otherwise `OFF`

## Verified Serial Output

```text
================ GET /telemetry/latest ================
HTTP status: 200 | Latency: 949 ms
Latest Temp      : 32.3 C
Latest Humidity  : 52.0 %
Last Seen At     : 2026-12-20T14:02:13+05:30
Last Protocol    : HTTPS
IRRIGATION STATE : ON (humidity < 60.0 %)

================ GET /telemetry/series ================
HTTP status: 200 | Latency: 1214 ms
Series field: temperature_c | Points returned: 11
  [1] 17:49 -> 29.8 C
  ...
  [11] 13:14 -> 32.3 C
