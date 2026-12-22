# Day 17 — CoAP Introduction & Constrained Devices

CoAP (**Constrained Application Protocol**, RFC 7252) is a lightweight REST-style protocol over **UDP** built for resource-constrained, battery-powered IoT nodes. Unlike HTTP (TCP + verbose headers) or MQTT (persistent TCP + broker keepalives), CoAP fits into a compact **4-byte fixed header** with short binary options, letting sleepy sensors wake, send one reading, and return straight to deep sleep.

## 1. Core Message Types & OBSERVE

| Mechanism | How It Works | Polyhouse Analogy / Usage |
|---|---|---|
| **CON (Confirmable)** | Requires an **ACK** from the receiver; if none arrives, the sender retransmits with exponential backoff. | Lossy polyhouse Wi-Fi at range, critical alerts, or actuator/config writes (similar in spirit to MQTT QoS 1 without TCP). |
| **NON (Non-confirmable)** | Fire-and-forget UDP datagram with no ACK or retransmission. | Periodic telemetry such as `60 s` temperature/humidity reads where one missed sample is acceptable (similar to MQTT QoS 0). |
| **OBSERVE (RFC 7641)** | Client sends a `GET` with the Observe option; the server pushes updates whenever the resource changes instead of being polled. | Replaces repetitive HTTP `GET` polling loops for live dashboards or gateway monitors; MQTT achieves a similar pattern with broker retain + publish. |

*(CoAP also defines `ACK` to acknowledge `CON` messages—often piggybacking the response payload—and `RST` to reject malformed or unknown messages.)*

## 2. CoAP vs. MQTT Quick Comparison

| Aspect | CoAP (UDP / DTLS) | MQTT (TCP / TLS) |
|---|---|---|
| **Transport & default port** | UDP `5683` (DTLS `5684` secure) | TCP `1883` (TLS `8883` secure) |
| **Paradigm** | REST-like `GET`/`POST`/`PUT`/`DELETE` + `OBSERVE` | Broker-mediated Pub/Sub (`nexforz/polyhouse/{node_id}/...`) |
| **Session overhead** | Stateless UDP; no TCP handshake or keepalive pings | Persistent TCP session + `PINGREQ`/`PINGRESP` keepalive |
| **Reliability** | Optional per-message (`CON` ACK/retry vs. `NON`) | TCP ordering + QoS 0/1/2 (`PubSubClient` 2.8 publishes QoS 0, subscribes QoS 1) |
| **Ideal node type** | Sleepy battery sensors waking briefly to send one packet | Mains/solar-powered ESP32 nodes needing live dashboards and instant commands |
| **Firewall / NAT behavior** | UDP `5683` is often blocked on corporate/campus Wi-Fi; NAT UDP mappings expire quickly | TCP `1883`/`8883` may also be blocked, though MQTT-over-WSS on `443/TCP` traverses standard egress |

## 3. Polyhouse CoAP Resource Mapping (Verified on Portal)

Verified on `2026-12-22` in the Nexforz Industrial IoT Learning Platform **CoAP Resources** module (`NODE 66`, `47 samples`, `LAB 44%`), which exposes CoAP-style paths over HTTPS using `X-Iot-Lab-Key` (for example, `GET https://careers.nexforz.com/api/iot-lab/v1/coap/sensors/temp`):

| Resource | Methods | Use |
|---|---|---|
| `/sensors/temp` | `GET`, `PUT` | Temperature reading / update |
| `/sensors/humidity` | `GET` | Humidity snapshot |
| `/actuators/valve` | `GET`, `PUT` | Irrigation valve state |
| `/meta/health` | `GET` | Node health (learning stub) |

### Sample Portal Response (`GET /sensors/temp`)

```json
{
  "protocol": "CoAP",
  "code": "2.05 Content",
  "content": {
    "temperature_c": 22.5,
    "humidity_pct": 88,
    "resource": "/sensors/temp",
    "method": "GET"
  }
}
```

- **Protocol simulation note:** The portal simulates CoAP verbs and status codes (`2.05 Content`) over HTTPS so browsers can test them without raw UDP `5683`; production sleepy-node deployments use native UDP CoAP/CoAPS (with Day 15's `IotLabCoapTransport` stub path `/v1/t` available for compact telemetry bursts).
- **Schema naming note:** The portal CoAP response returns flat `temperature_c` and `humidity_pct` fields (matching Day 9 query naming), whereas `SensorBundle` v1 firmware payloads from `bench-ZEL-RSKR3` (DHT11 on `GPIO 27`) use nested `sensors.temp_c` and `sensors.humidity_pct`.

## 4. ESP32 Stack Note (Arduino vs. ESP-IDF)

- **Arduino path (current lab):** Arduino lacks a first-class, officially maintained CoAP stack equivalent to `HTTPClient` or `PubSubClient`; intermediate builds document architecture and use the Day 15 `IotLabCoapTransport` stub (`coap://127.0.0.1:5683`, `coaps://careers.nexforz.com:5684`).
- **Production path (ESP-IDF):** Use the native **`esp_coap`** / **`libcoap`** component in ESP-IDF when migrating hot-path constrained firmware to CoAP/CoAPS (with DTLS PSK or certificate-based security).

## 5. Firewall & Anti-Duplication Rules

- **Firewall planning:** Outbound/inbound **UDP `5683`** (and DTLS `5684`) is frequently blocked on corporate, campus, or cellular Wi-Fi. In production, place CoAP sensors on an isolated local VLAN talking to a mains-powered polyhouse gateway, which forwards upstream over **MQTTS (`8883/TCP`)** or **HTTPS (`443/TCP`)**.
- **Avoid duplicate telemetry:** Avoid transmitting the same reading over both MQTT and CoAP during normal operation—pick one primary transport per node tier, reserving a second transport strictly as a failover backup path.
