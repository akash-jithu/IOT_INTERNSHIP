# Polyhouse Sensor Use-Case Matrix (CoAP vs. MQTT)

Guidelines for deciding which polyhouse nodes use **CoAP** (UDP) versus **MQTT** (TCP), plus when **HTTPS REST** handles archival/backup tasks.

## Sensor & Node Selection Matrix

| Polyhouse Node / Sensor | Power Source | Wake / Send Interval | Primary Protocol | Mode / Reliability | Why This Protocol Fits |
|---|---|---|---|---|---|
| **Core climate controller (`bench-ZEL-RSKR3`, DHT11/DHT22 + relays)** | Mains / USB (or large solar + LiFePO₄) | Every `60 s` + instant remote commands | **MQTT** (`MQTTS 8883/TCP`) | QoS 0 telemetry, QoS 1 commands, LWT `offline` | Needs low-latency push commands (`set_interval`, `mist_pulse`), retained status, and broker fan-out to dashboards |
| **Auxiliary temp/humidity clusters (far end of polyhouse)** | Li-ion / LiFePO₄ battery pack | `~55 s` deep sleep (`60 s` cycle) or `5–15 min` | **CoAP** (`5683/UDP` local; `5684` DTLS) | `CON` at weak-RSSI edge, `NON` close to gateway | Avoids TCP handshake and broker keepalive overhead; `CON` retries cleanly over lossy Wi-Fi at range |
| **Remote soil-moisture / substrate probes (ESP8266 / sleepy MCU)** | Battery (rechargeable pack or primary cell) | Every `15–60 min` | **CoAP** (`5683/UDP` → gateway) | `NON` (or `CON` for critical dry alerts) | Shortest radio-on burst per wake; pairs well with a compact payload (JSON now, CBOR later) |
| **Misting / fan / valve actuator node** | Mains / 24 V PSU | Always listening | **MQTT** (`MQTTS 8883/TCP`) | QoS 1 subscribed command + ACK + LWT | Safety-critical actuator needs instant broker push, `command_id` idempotency (Day 13), and offline alerts |
| **Local gateway / archival log flusher** | Mains / Pi / Edge box | Hourly / on-demand bulk | **HTTPS REST** (`443/TCP`) | `POST /api/iot-lab/v1/telemetry` (`202`) | Crosses strict `443/TCP` firewalls easily; handles bulk uploads and historical `/series` reads (Day 9 / 16) |

## When Nexforz Chooses CoAP Over MQTT

Nexforz generally chooses **CoAP** for **remote, battery-powered sensor clusters** where:
1. Nodes sleep for most of the cycle (`~55 s` to `60 min`) and wake briefly to push a single reading.
2. Downlink commands are rare or can wait until the sensor's next scheduled wake window (no live relay control).
3. A mains-powered polyhouse gateway exists on the same local network to bridge UDP `5683` safely to the cloud broker/API (avoiding direct public internet UDP exposure).
4. Optional local multicast discovery (`GET /.well-known/core`) helps provision clusters without hardcoding broker hostnames.

Keep **MQTT** for powered controllers, actuators, and `bench-ZEL-RSKR3` live telemetry, and avoid publishing the same sample on both MQTT and CoAP unless the second path is explicitly gated as a failover backup.
