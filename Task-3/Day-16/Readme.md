# Task 3 — Day 16: HTTP POST `SensorBundle` to Nexforz IoT Lab

Production-oriented ESP32 HTTPS telemetry firmware (`fw_version: "0.16.0"`) posting Day 8 `SensorBundle` v1 payloads every 60 s to `https://careers.nexforz.com/api/iot-lab/v1/telemetry` with `X-Iot-Lab-Key`, explicit `202`/`401`/`422` handling, 3-retry exponential backoff for transient errors, heap/latency logging, and a bounded SPIFFS offline queue (`/queue.log`).

## Deliverables

- **Firmware:** `firmware/day16_https_post.ino` (`secrets.example.h` template included; real `secrets.h` is Git-ignored)
- **API Reference:** `docs/IOT_LAB.md` (base URL, endpoints, `device_id`, status codes)
- **Latency Notes:** `docs/latency_comparison.md` (HTTPS POST vs. Day 9 GET vs. Day 12 MQTT QoS 0)
- **Verification Screenshots:**
  - `images/day16_serial_202_and_401.jpg` — Serial `202`, `BADKEY` `401` recovery, latency, and heap stats
  - `images/day16_iot_lab_dashboard.jpg` — Ingested telemetry visible on Nexforz IoT Lab dashboard
  - `images/day16_curl_and_latest.jpg` — PowerShell `curl.exe` `POST` (`202` + `401`) and `GET /telemetry/latest`

## Interactive Serial Commands (`115200` baud, New Line)

- `NOW` — trigger an immediate telemetry POST
- `BADKEY` — send one request with an invalid key to verify `401` logging without stopping the loop
- `STATUS` — display Wi-Fi state, RSSI, free/min heap, and SPIFFS queue depth
- `DRAIN` — manually drain queued `/queue.log` entries
