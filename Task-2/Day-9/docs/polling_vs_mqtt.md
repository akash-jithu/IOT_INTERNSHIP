```markdown
# HTTP GET Polling vs. MQTT Push (Subscribe)

## Measured Baseline (ESP32 over Wi-Fi)

During Day 9 testing on `bench-ZEL-RSKR3`, each HTTPS GET cycle incurred a fresh TLS handshake and HTTP round-trip:

- `GET /telemetry/latest`: **949 ms**
- `GET /telemetry/series?field=temperature_c&limit=24`: **1214 ms**
- Configured poll cadence: **30 seconds**

Because the ESP32 only checks the server once every 30 seconds, a remote threshold change or manual override experiences a worst-case reaction delay of **~31 seconds** (30 s poll wait + ~1 s HTTPS round-trip), while still consuming bandwidth and TLS CPU cycles even when nothing has changed.

## Comparison

| Dimension | HTTP GET Polling | MQTT Push (Subscribe) |
|---|---|---|
| **Delivery model** | Client repeatedly asks server for updates | Broker pushes messages to subscribed devices immediately |
| **Command latency** | High (`0` to `POLL_INTERVAL` + ~1 s TLS overhead; up to ~31 s here) | Low (typically `< 200 ms` over a persistent TCP/TLS session) |
| **Network & TLS overhead** | New TLS handshake and full HTTP headers every poll | Single persistent connection; compact 2-byte+ binary headers |
| **Battery / CPU impact** | Higher if polled frequently; idle polls waste cycles | Lower for continuous listening; no wasted empty polls |
| **Historical queries** | Well-suited (`/telemetry/series`, `/telemetry?limit=50`) | Not designed for historical range queries |
| **Debugging simplicity** | Very easy (browser, API Explorer, `curl`) | Requires broker, topics, QoS, and reconnect handling |

## When to Prefer Each

- **Use HTTP GET polling** for dashboards, analytics, historical time-series fetches (`/telemetry/series`), and low-urgency status checks where 30–60 s delay is acceptable.
- **Prefer MQTT subscribe (push)** for actuator commands (irrigation pump/valve ON/OFF, emergency shutoff, remote config updates) where low latency, minimal bandwidth, and avoiding empty polling cycles matter—the architecture used in Days 12–13.
