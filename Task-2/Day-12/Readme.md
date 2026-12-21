# Task 2 — Day 12: ESP32 MQTT Publish (`SensorBundle` v1)

ESP32 firmware publishing Day 8 `SensorBundle` v1 JSON payloads to a local Eclipse Mosquitto `2.1.4` broker over Wi-Fi using `PubSubClient` 2.8, MAC-derived client IDs, retained online/LWT offline status, and exponential backoff reconnect.

## Deliverables

- **Firmware:** `firmware/day12_mqtt_publish.ino` (`secrets.example.h` template included; real `secrets.h` is Git-ignored)
- **Reconnect Test Log:** `docs/reconnect_test_log.md`
- **Verification Screenshots:**
  - `images/mqtt_publish_and_broker.jpg` — Live MQTT connect, 512-byte buffer check, QoS 0 publishes (`180 / 512 bytes`), and Mosquitto keepalive/publish logs
  - `images/mqtt_reconnect_recovery.jpg` — Broker stop/restart, 5 `FAILED rc=-2` retries, automatic reconnect, retained `online` republish, and resumed telemetry
  - `images/mosquitto_sub_telemetry.jpg` — Full untruncated `SensorBundle` JSON captured in `mosquitto_sub -t "nexforz/polyhouse/#" -v`

## Configuration

- **MCU / Sensor:** ESP32-WROOM-32 (`COM3`, `115200` baud) + DHT11 on `GPIO 27`
- **Client ID:** `polyhouse-` + last 3 MAC bytes hex (`polyhouse-094d3c` on bench unit)
- **Broker:** `10.101.179.66:1883` (configured via `MQTT_BROKER` / `MQTT_PORT` in local `secrets.h`)
- **Packet Buffer:** `mqtt.setBufferSize(512)` (raised from default 256 bytes)
- **Publish Interval:** `60 seconds` (`PUBLISH_INTERVAL_MS = 60000`, QoS 0, non-retained)
- **Topics:**
  - Telemetry: `nexforz/polyhouse/bench-zel-rskr3/telemetry`
  - Status / LWT: `nexforz/polyhouse/bench-zel-rskr3/status` (`online` retained / LWT `offline` QoS 1 retained)
- **Reconnect Policy:** Non-blocking exponential backoff (`1 s` → `2 s` → `4 s` → `8 s` → `16 s`, capped at `30 s`)
