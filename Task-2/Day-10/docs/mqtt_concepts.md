# MQTT Protocol & Pub/Sub Mental Model

## Broker vs. Client

- **Broker:** The central message router (for example, Eclipse Mosquitto or the Nexforz MQTT broker). Clients never connect directly to each other; instead, every device and dashboard opens a persistent TCP/TLS connection to the broker. The broker tracks active subscriptions, filters incoming messages by topic, enforces QoS, stores retained messages, and fires Last Will messages when clients drop unexpectedly.
- **Client:** Any device, script, or application that connects to the broker to **publish** messages, **subscribe** to topics, or both. An ESP32 polyhouse node is a client (publishing sensor telemetry and subscribing to irrigation commands), and the web dashboard or `mosquitto_sub` CLI is also a client.
- **Decoupling:** Publishers only need to know the broker address and topic name—never the IP addresses or count of subscribers. Adding a new analytics service or alert monitor to a 50-node polyhouse fleet requires zero firmware changes on the ESP32s.

## Core Terms

- **Topic:** A UTF-8 hierarchical path separated by `/` (e.g., `nexforz/polyhouse/polyhouse-01/telemetry`) used by the broker to route messages.
- **Payload:** The actual message body (compact JSON `SensorBundle` v1 under 512 bytes for telemetry, or short strings like `online` / `offline` for status).
- **QoS (Quality of Service):** Delivery guarantee between a client and the broker:
  - **QoS 0 (At most once):** Fire-and-forget. Single packet, no acknowledgment, lowest overhead.
  - **QoS 1 (At least once):** Broker/client retries until `PUBACK` is received. Guaranteed delivery, but duplicates are possible—handlers must be idempotent.
  - **QoS 2 (Exactly once):** Four-step handshake (`PUBLISH` → `PUBREC` → `PUBREL` → `PUBCOMP`). Highest latency and RAM/CPU cost; rarely used on constrained ESP32 nodes.

## QoS 0 vs. QoS 1 for Polyhouse Telemetry & Commands

| Dimension | QoS 0 (Fire-and-Forget) | QoS 1 (At-Least-Once) |
|---|---|---|
| **Packet exchange** | 1 packet (`PUBLISH`) | 2 packets (`PUBLISH` + `PUBACK`) |
| **Delivery guarantee** | Best effort; may drop during Wi-Fi blips | Guaranteed delivery; may arrive more than once |
| **Bandwidth & CPU cost** | Minimal | Low–moderate (retry buffer + ACK) |
| **Best fit in polyhouse** | **Periodic telemetry** (`.../telemetry` every 60 s) — losing one sample is harmless because the next arrives in 60 s | **Actuator commands & status** (`.../command/irrigation`, `.../status`) — a missed `OFF` command could flood a crop bed |
| **Handler requirement** | None | **Idempotent** (e.g., `"cmd": "ON"` instead of `"toggle"`, so a duplicate packet leaves the valve in the same state) |

## Retained Messages & Last Will Testament (LWT)

- **Retained Flag (`-r`):** Tells the broker to store the **last known message** on a topic and immediately deliver it to any new subscriber. Without `retained`, a freshly opened dashboard would show "Unknown" until the node's next publish cycle.
- **LWT Offline Alert Use Case (Polyhouse Fleet):**
  1. When `polyhouse-01` connects to the broker, it registers an LWT on topic `nexforz/polyhouse/polyhouse-01/status` with payload `"offline"`, `QoS 1`, and `retained = true`.
  2. Immediately after connecting, the node publishes `"online"` (`QoS 1`, `retained = true`) to the same topic.
  3. If `polyhouse-01` loses power, crashes, or drops Wi-Fi without sending a clean `DISCONNECT`, the broker detects the missed keep-alive heartbeat and automatically publishes `"offline"` (retained) to `nexforz/polyhouse/polyhouse-01/status`.
  4. The dashboard subscribed to `nexforz/polyhouse/+/status` immediately turns the node indicator red and triggers an operator alert—even if the dashboard opens hours later, the retained `"offline"` message still reflects the fault.

## Relating MQTT to Nexforz IoT Lab HTTP (Day 14 Preview)

- **HTTP/HTTPS REST (`/api/iot-lab/v1/telemetry`, `/latest`, `/series`):** Best for stateless request/response operations—web dashboards, API Explorer debugging, historical time-series queries, and infrequent batch uploads. Each request carries full HTTP headers and TLS setup overhead (~1 s measured on ESP32 in Day 9).
- **MQTT Pub/Sub:** Best for continuous, bidirectional edge communication—low-overhead periodic telemetry, instant push commands to actuators, fleet-wide status monitoring via LWT/retained messages, and scaling to 50+ polyhouse nodes without polling overhead.
