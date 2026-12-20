# Task 2 — Day 8: SensorBundle JSON Schema (v1)

Structured, versioned JSON telemetry packaging for ESP32 (`bench-ZEL-RSKR3`, firmware `0.8.0`) with ArduinoJson serialization/deserialization, pre-upload validation, and `< 512`-byte MQTT buffer compliance.

## Deliverables

- **Schema v1 Doc:** `docs/payload_schema_v1.json`
- **Sample JSON Payloads:** `docs/sample_payloads.json`
- **SensorBundle Module:** `firmware/day08_sensor_bundle.ino` (`secrets.example.h` template included; real `secrets.h` is Git-ignored)
- **Verification Screenshots:** `images/serial_unit_tests_and_post.png`, `images/serial_live_telemetry.png`

## Hardware & Configuration

- **MCU:** ESP32-WROOM-32 Dev Module (`COM3`, `115200` baud)
- **Sensor:** DHT11 connected to `3V3`, `GND`, and `GPIO 27`
- **Time Sync:** NTP UTC (`pool.ntp.org`, `time.nist.gov`) — placeholder `1970-01-01` timestamps are blocked from upload
- **Endpoint:** `POST https://careers.nexforz.com/api/iot-lab/v1/telemetry`

## Verification Results

- **Round-Trip Serialize/Deserialize Test:** `PASS` (strict type, required-field, and overflow checks)
- **Invalid Bundle Rejection (`sensor_valid: false`):** `PASS` (rejected locally, upload skipped)
- **Independent `NaN` Rejection (`sensor_valid: true`):** `PASS`
- **Compact Payload Size:** `179 / 512 bytes` (333-byte margin for PubSubClient/MQTT)
- **Live HTTPS POST:** `HTTP 202` accepted (`id: 3103`, `id: 3104`)
