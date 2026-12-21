# Day 12 — Mosquitto Restart & Reconnect Test Log

- **Date:** 2026-12-21
- **ESP32 Node:** `bench-ZEL-RSKR3` (`10.101.179.229`, MQTT client ID `polyhouse-094d3c`)
- **Broker:** Eclipse Mosquitto `2.1.4` (`10.101.179.66:1883`, `C:\mosquitto-lab\mosquitto.conf`)
- **Firmware:** `day12_mqtt_publish.ino` (`0.12.0`, `PubSubClient` 2.8, `setBufferSize(512)`)

## Test Sequence & Observations

1. **Steady-state publishing (before stop):**
   - Broker logged `PINGREQ` / `PINGRESP` keepalive exchanges with `polyhouse-094d3c` every ~30 s (`1797839194`, `1797839223`, `1797839254`, `1797839284`, `1797839314`).
   - Broker received QoS 0 `PUBLISH` (`d0, q0, r0, m0`, `180 bytes`) on `nexforz/polyhouse/bench-zel-rskr3/telemetry` roughly every 60 s (including `1797839253`).
   - Serial Monitor logged `MQTT buffer size set to 512 bytes: OK`, `Payload size : 180 / 512 bytes`, and `Result : OK` for `ts` `2026-12-21T07:47:...` and `2026-12-21T07:48:...`.

2. **Broker stopped (`1797839330` / ~`13:18:50 IST`):**
   - Mosquitto was terminated in PowerShell.
   - ESP32 remained online on Wi-Fi and logged 5 non-blocking reconnect attempts returning `FAILED rc=-2` (connect failed) with exponential backoff (1 s → 2 s → 4 s → 8 s → 16 s, capped at 30 s).

3. **Broker restarted (`1797839387` / ~`13:19:47 IST`):**
   - Mosquitto `2.1.4` restarted cleanly on IPv4 port `1883`.
   - On the next backoff retry, Serial Monitor printed:
     - `Connecting to MQTT broker 10.101.179.66:1883 as polyhouse-094d3c ... OK`
     - `Published retained status: online -> nexforz/polyhouse/bench-zel-rskr3/status`
     - `--- MQTT Telemetry Publish (QoS 0) ---` (`ts` `2026-12-21T07:49:...`, `180 / 512 bytes`, `Result : OK`)
