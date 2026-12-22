# Day 16 — HTTPS POST vs. Day 12 MQTT Publish Latency Comparison

Comparison of `bench-ZEL-RSKR3` (`SensorBundle` v1, ~179–182 B JSON) across cloud HTTPS and local MQTT transports. Update the two **Measured (pending run)** entries with your Serial Monitor outputs from Day 16 (`latency=... ms`, `free_heap=...`) and an optional timed `mqtt.publish()` call on Day 12.

| Metric | Day 16 HTTPS POST (Production Cloud) | Day 9 HTTPS GET (Measured Reference) | Day 12 MQTT QoS 0 Publish (Local Mosquitto `1883`) |
|---|---|---|---|
| **Endpoint / Broker** | `POST https://careers.nexforz.com/api/iot-lab/v1/telemetry` | `GET /telemetry/latest` & `/series` | `10.101.179.66:1883` (`nexforz/polyhouse/bench-zel-rskr3/telemetry`) |
| **Payload Size** | ~179–182 B (`SensorBundle` v1) | Response ~92 B (`/telemetry` `202`) | 180 B (measured Day 12) |
| **Wire Bytes / Event (est.)** | ~4.5–7.0 KB (cold TLS handshake + HTTP headers) | Multi-KB (cold TLS + headers) | ~308 B steady-state TCP + ACK (~564–680 KB/day w/ 30 s keepalive) |
| **Latency (ms)** | Record from Serial (`latency=... ms`; typically ~800–1,800 ms cold TLS) | `949 ms` (`/latest`), `1,214 ms` (`/series?limit=24`) | Local TCP socket write only (typically ~1–10 ms QoS 0 on LAN; not timed on Day 12) |
| **Session Model** | Cold TCP + TLS handshake per 60 s POST | Cold TCP + TLS handshake per GET | Persistent TCP socket + ~30 s `PINGREQ`/`PINGRESP` keepalive |
| **Delivery Confirmation** | Synchronous HTTP `202` + DB record `id` | HTTP `200` JSON body | None at QoS 0 (`PubSubClient::publish()` confirms buffer write, not broker commit) |
| **Heap Impact (ESP32)** | Record `free_heap` / `min_heap` from Serial (TLS buffers typically allocate tens of KB transiently) | Similar TLS allocation peak | Lightweight (~512 B packet buffer, no TLS stack in lab mode) |
| **Firewall / NAT Egress** | Outbound `443/TCP` (broadly permitted) | Outbound `443/TCP` | `1883/TCP` LAN-only; prod needs `8883/TCP` or WSS `443/TCP` |

## Key Takeaway

- **Why MQTT feels dramatically faster:** `PubSubClient` QoS 0 writes ~228 B onto an already-open LAN TCP socket and returns right away without a TLS handshake or backend DB ACK.
- **Why HTTPS POST still earns a slot:** It crosses strict `443/TCP` farm firewalls, delivers an explicit `202` + record `id` (or `401`/`422` diagnostics), and acts as a clean archival upload or broker-down failover path.
- **Memory hygiene:** Day 16 serializes into a static `char payloadBuf[512]`, passes it directly to `http.POST(uint8_t*, size_t)`, and calls `http.end()` on every exit path to reduce heap fragmentation.
