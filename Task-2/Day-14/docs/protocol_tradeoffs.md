# Day 14 — HTTP REST vs. MQTT vs. CoAP Trade-offs

Protocol evaluation for the Nexforz polyhouse fleet using measured payloads and latencies from Days 7–13 on `bench-ZEL-RSKR3` (ESP32-WROOM-32, DHT11 on `GPIO 27`). Figures involving headers, handshakes, and CoAP framing are approximate estimates under standard IPv4 assumptions noted below.

## 1. Decision Matrix (9 Criteria × 3 Protocols)

| Criterion | HTTP / HTTPS REST | MQTT (TCP / TLS) | CoAP (UDP / DTLS) |
|---|---|---|---|
| **Transport & paradigm** | TCP; stateless request/response | TCP; stateful publish/subscribe via broker | UDP; lightweight REST-like request/response + Observe |
| **Header & framing overhead** | High (`~190–260 B` request + `~180–300 B` response headers per call) | Low (`2 B` minimum; `3 B` fixed + topic length here on persistent TCP) | Very low (`4 B` fixed header + compact options + `1 B` payload marker) |
| **Session & handshake cost** | New TCP + TLS handshake per call unless keep-alive/session reuse is active | One TCP/TLS handshake kept alive across many publishes | No TCP handshake; DTLS adds handshake if enabled without session reuse/PSK |
| **Command delivery latency** | Slow when polling (`0` to `POLL_INTERVAL` + `~1 s` TLS; up to `~31 s` at 30 s poll) | Fast push over persistent socket (typically under `200 ms` on local/regional broker) | Fast for always-on/Observe nodes; delayed until next wake window on sleepy nodes |
| **Battery / radio-on impact** | Heavy on frequent sends or polling; idle polls waste CPU and radio time | Moderate on mains/frequent nodes; reconnect & keepalive pings drain small coin cells | Lowest for sleepy battery nodes (short UDP burst, minimal state, then deep sleep) |
| **Reliability & loss handling** | Built-in TCP ordering and HTTP status codes (`202`, `401`, `422`) | TCP + QoS 0/1/2 (`PubSubClient` 2.8 publishes at QoS 0, subscribes QoS 1) | `NON` (fire-and-forget) or `CON` (ACK/retransmit); lossy Wi-Fi may favor `CON` |
| **Firewall & NAT traversal** | Easiest — HTTPS `443/TCP` is typically open outbound everywhere | `1883/8883/TCP` often blocked on strict farm/corporate NATs; WSS on `443/TCP` bypasses | Harder — UDP `5683/5684` often dropped by NATs; short UDP mapping timeouts |
| **Built-in IoT primitives** | Caching, standard REST semantics, bulk/range queries | Fan-out topics, wildcards (`+`, `#`), retained messages, LWT offline alerts | Built-in Observe (push updates) and multicast discovery (`224.0.1.187` / IPv6) |
| **ESP32 developer ergonomics** | Easiest (`HTTPClient`, browser, curl, Nexforz API Explorer) | Good (`PubSubClient` 2.8, `mosquitto_pub/sub`, rich broker tooling) | Steeper (native in ESP-IDF; Arduino relies on third-party `libcoap`/CoAP ports) |

## 2. Bytes-on-Wire Estimate for Your Actual `SensorBundle` v1 Payload

Measured baseline payloads from this repo:
- **Day 8 (HTTPS `fw_version: "0.8.0"`):** **`179 bytes`**  
  `{"schema_version":1,"node_id":"bench-ZEL-RSKR3","ts":"2026-12-20T08:30:12Z","fw_version":"0.8.0","sensors":{"temp_c":32.3,"humidity_pct":55},"time_valid":true,"sensor_valid":true}`
- **Day 8 HTTP 202 response body:** **`92 bytes`**  
  `{"status":"accepted","protocol":"HTTPS","id":3104,"recorded_at":"2026-12-20T14:00:13+05:30"}`
- **Day 12–13 (MQTT `fw_version: "0.12.0"` / `"0.13.0"`):** **`180 bytes`** on topic `nexforz/polyhouse/bench-zel-rskr3/telemetry` (**`43 bytes`**)

### Single Telemetry Event Breakdown (Assumptions: IPv4, 180 B Payload)

| Protocol Mode | App / Framing Breakdown | Network + Transport Overhead | Est. Total per Event | Est. Daily / Node (60 s = 1,440 events) | Est. Daily / 50 Nodes |
|---|---|---|---|---|---|
| **MQTT QoS 0 (TCP 1883, steady state)** | `3 B` fixed header (`225 B` rem. len takes 2 B) + `2 B` topic len + `43 B` topic + `180 B` payload = **`228 B`** | `40 B` TCP/IPv4 (`268 B` one-way) + `40 B` TCP ACK | **`~308 B`** (+ `~84–164 B/min` if keepalive = `30 s`) | **`~564–680 KB`** (or `~444 KB` if keepalive `>= 60 s`) | **`~28–34 MB`** |
| **MQTT QoS 0 (TLS 8883, steady state)** | Same `228 B` MQTT packet + `~22–40 B` TLS record overhead | `40 B` TCP/IPv4 + `40 B` TCP ACK (handshake `~3.5–6 KB` once per session) | **`~330–350 B`** | **`~600–740 KB`** | **`~30–37 MB`** |
| **HTTP/1.1 POST (warm TCP, no TLS)** | Req: `~190–260 B` headers + `180 B` body; Resp: `~180–300 B` headers + `92 B` body | `~120–200 B` TCP/IPv4 across req/resp/ACKs | **`~760–1,030 B`** | **`~1.1–1.5 MB`** | **`~55–74 MB`** |
| **HTTPS POST (cold per call, Day 7–8 sketch)** | Same HTTP req/resp (`~640–830 B`) + TLS record framing (`~25–40 B`/record) | TCP 3-way/FIN (`~300–400 B`) + TLS 1.2/1.3 handshake (`~3.5–6 KB`*) | **`~4.5–7.0 KB`** | **`~6.5–10.1 MB`** | **`~325–505 MB`** |
| **CoAP `NON` (UDP 5683, `/v1/t`)** | `4 B` header + `2 B` token + `5 B` URI-Path (`/v1/t`) + `2 B` Content-Format (`50`) + `1 B` `0xFF` + `180 B` payload = **`194 B`** | `28 B` UDP/IPv4 (no TCP handshake or keepalive) | **`~222 B`** | **`~320 KB`** | **`~16 MB`** |
| **CoAP `CON` (UDP 5683, `/v1/t`)** | Same `194 B` request + `~6–12 B` piggybacked ACK | `28 B` req + `28 B` ACK UDP/IPv4 | **`~256–265 B`** | **`~369–382 KB`** | **`~18.5–19 MB`** |

*\*Cold TLS handshake size depends heavily on the server's certificate chain, TLS 1.2 vs. 1.3, and whether session resumption is used. Switching MQTT or CoAP payloads from JSON to binary CBOR later would typically cut the 180 B payload roughly in half.*

### Measured Latency Context (Day 9 vs. MQTT Push)

- **Measured Day 9 HTTPS GET:** `GET /telemetry/latest` took **`949 ms`**; `GET /telemetry/series?field=temperature_c&limit=24` took **`1214 ms`**.
- **Polling reaction delay:** With a `30 s` poll interval, worst-case command lag is roughly **`~31 s`**.
- **MQTT persistent push:** Avoids repeated TLS handshakes and empty polls, typically delivering commands in under a fraction of a second on a local LAN or regional broker.

## 3. Farm Firewall & NAT Behavior (Lab vs. Production)

| Port / Protocol | Usage | Lab Status (Day 11–13) | Typical Production Farm / Cellular Firewall | NAT Traversal Note |
|---|---|---|---|---|
| **TCP `443`** | HTTPS REST (`/api/iot-lab/v1/...`) | Outbound allowed by default | Almost universally open outbound | Stateful TCP connection; works reliably across carrier-grade NAT |
| **TCP `1883`** | Plaintext MQTT | Inbound Windows Firewall rule on `LocalSubnet` (`10.101.179.66`) | Usually **blocked** (and unsafe — no encryption/auth on internet) | Keep restricted to isolated LAN/VPN labs only |
| **TCP `8883`** | MQTTS (MQTT over TLS) | Not used yet (Day 18 target) | Sometimes blocked by strict enterprise/school firewalls | Persistent TCP; keepalive (`30–60 s`) keeps NAT mapping open |
| **TCP `443` (WSS)** | MQTT over WebSockets + TLS | Not used yet | Generally open outbound (looks like HTTPS traffic) | Best fallback when a farm router blocks outbound `8883` |
| **UDP `5683` / `5684`** | CoAP / CoAPS (DTLS) | Previewed only (Day 17) | Frequently dropped or rate-limited on public Wi-Fi / cellular | Short NAT UDP timeouts (often `30–120 s`); favors outbound-initiated pushes or gateway proxy |

**Operational takeaway:** For LAN labs, binding Mosquitto to `0.0.0.0:1883` with a `LocalSubnet` firewall rule is sufficient. For production farms crossing residential ISPs or cellular modems, prefer **MQTTS (`8883/TCP`)** with **MQTT-over-WSS (`443/TCP`)** as a fallback, and keep **HTTPS (`443/TCP`)** for archival/API operations.

## 4. When CoAP Beats MQTT

CoAP generally outperforms MQTT when nodes are:
- **Battery-constrained and sleepy** (e.g., CR2032 or Li-SOCl₂ soil-moisture probes waking every 15–60 minutes): waking, connecting TCP/TLS, subscribing, and shutting down wastes significant millijoules compared to sending one UDP datagram and immediately returning to deep sleep.
- **Operating on constrained lossy links** (802.15.4 / Thread / LoRa-adjacent IP meshes) where TCP head-of-line blocking and keepalive pings degrade reliability or battery life.
- **Using local multicast** (e.g., discovering a local polyhouse gateway or issuing a broadcast sync/query across sleeping sensors without broker round-trips).

On **mains-powered Wi-Fi ESP32 nodes** sending every `60 s` and accepting instant commands, **MQTT** generally remains the stronger choice because Wi-Fi already supports persistent TCP, broker LWT detects dead nodes quickly, and tooling (`Mosquitto`, `PubSubClient`, dashboards) is simpler.

## 5. Linking Into the Nexforz Platform (Day 15)

The `SensorBundle` v1 JSON schema (`schema_version: 1`, `node_id`, `ts`, `fw_version`, `sensors.{temp_c, humidity_pct}`, `time_valid`, `sensor_valid`) stays identical across protocols so **Day 15** platform integration can consume a single canonical contract:

- **MQTT (`nexforz/polyhouse/{node_id}/telemetry`, `.../command`, `.../command/ack`, `.../status`):** Primary live path for real-time dashboards, alerts (LWT), and low-latency remote commands.
- **HTTPS REST (`careers.nexforz.com/api/iot-lab/v1/telemetry`, `/latest`, `/series`):** Complements the broker for browser/API Explorer debugging, archival batch/config uploads, and historical charting queries (`limit=24` or `limit=50`).
- **Avoid duplicate dual-uploads:** Do **not** upload the same sample over both MQTT and HTTPS during normal operation—that wastes bandwidth and risks double-counting rows. Choose **one** primary ingestion path and reserve the other strictly as an offline/broker-down backup buffer (or ingest MQTT → backend DB once on the server side).
