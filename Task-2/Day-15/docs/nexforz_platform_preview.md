# Day 15 — Nexforz IoT Platform Architecture Preview

> **Status note:** Dedicated fleet HTTP and MQTTS endpoints on `careers.nexforz.com` are planned and **not yet live** for this cohort. Endpoint paths, ports, and payload/header names below are subject to change—verify updates via `GET /api/iot-lab/v1/instance` and portal announcements.

## 1. End-to-End Platform Architecture

```text
┌────────────────────────────────── Edge / Field Layer ──────────────────────────────────┐
│  ESP32 Polyhouse Nodes (e.g., bench-ZEL-RSKR3, polyhouse-01, polyhouse-02)             │
│  DHT11/DHT22 + Actuators (simulated in lab) + future CR2032 soil probes                │
│  Unified App Layer: SensorBundle v1  ──►  CloudTransport interface                     │
│       ├── IotLabHttpsTransport   (HTTPS POST / GET /instance)                          │
│       ├── IotLabMqttTransport    (MQTTS pub telemetry, sub command, LWT status)        │
│       └── IotLabCoapTransport    (CoAP/CoAPS UDP — Day 17 sleepy-node path)            │
└───────────────────┬───────────────────────────────┬───────────────────────┬────────────┘
                    │ HTTPS 443/TCP                 │ MQTTS 8883/TCP        │ CoAPS 5684/UDP
                    │ (X-Iot-Lab-Key / token)       │ (TLS + per-device ACL)│ (gateway bridge)
                    ▼                               ▼                       ▼
┌──────────────────────────── Nexforz Cloud Platform (Planned) ──────────────────────────┐
│  API Gateway / Endpoint Discovery       MQTT Fleet Broker              CoAP Bridge     │
│  - GET  /api/iot-lab/v1/instance        - careers.nexforz.com:8883     (optional edge  │
│  - POST /api/iot-lab/v1/telemetry       - Plain 1883 disabled in prod   or gateway     │
│    (alt draft: /api/v1/iot/telemetry)   - Topics: nexforz/polyhouse/    ingress)       │
│  - Auth: X-Iot-Lab-Key / device token     {device_id}/telemetry|status|command|ack     │
└───────────────────┬───────────────────────────────┬────────────────────────────────────┘
                    │                               │
                    └───────────────┬───────────────┘
                                    ▼
┌─────────────────────── Validation, Ingest & Storage Layer ─────────────────────────────┐
│  - Token/JWT authentication & schema_version validator (202 Accepted + record id)      │
│  - Time-series database (telemetry history, sensor_valid/time_valid flags)             │
│  - Device registry & status store (online / LWT offline, fw_version, command ACKs)     │
└───────────────────────────────────┬────────────────────────────────────────────────────┘
                                    ▼
┌─────────────────────── Application & Review Layer ─────────────────────────────────────┐
│  - careers.nexforz.com IoT Lab Portal (per-intern API keys, charts, API Explorer)      │
│  - Real-time fleet dashboards (subscribing to MQTT/WebSocket live updates)             │
│  - Historical queries (/telemetry/latest, /telemetry/series?field=...&limit=...)       │
│  - Capstone review console & Learning Exercises (HTTPS + MQTT + CoAP checks)           │
└────────────────────────────────────────────────────────────────────────────────────────┘
```

## 2. Planned Endpoints & Endpoint Discovery

| Component | Current Cohort Lab | Planned Platform Endpoint (Subject to Change) |
|---|---|---|
| **Endpoint discovery** | `GET /api/iot-lab/v1/instance` | `GET https://careers.nexforz.com/api/iot-lab/v1/instance` |
| **HTTP telemetry ingest** | `POST /api/iot-lab/v1/telemetry` (`202 Accepted`) | `POST https://careers.nexforz.com/api/iot-lab/v1/telemetry` *(alternate draft noted in brief: `/api/v1/iot/telemetry`)* |
| **MQTT broker** | Local Mosquitto `10.101.179.66:1883` (plaintext TCP) | `mqtts://careers.nexforz.com:8883` (TLS required; plain `1883` disabled) |
| **MQTT topics** | `nexforz/polyhouse/bench-zel-rskr3/...` | `nexforz/polyhouse/{device_id}/telemetry`, `.../status`, `.../command`, `.../command/ack` |
| **CoAP endpoint** | Previewed only (Day 17) | `coaps://careers.nexforz.com:5684` (or local polyhouse gateway bridge) |

> **Tip:** Firmware should query `GET /api/iot-lab/v1/instance` during provisioning or boot to discover active URLs instead of hardcoding paths that may move between staging and production.

## 3. `SensorBundle` v1 Field Mapping (Lab → Future API Spec Draft)

| `SensorBundle` v1 Field (Day 8 / 12–13) | Type & Example | Current IoT Lab REST (`/api/iot-lab/v1/...`) | Planned MQTTS (`.../telemetry`) | Draft Future Fleet API (`/api/v1/iot/telemetry`, tentative) |
|---|---|---|---|---|
| `schema_version` | `int` (`1`) | `schema_version` (payload contract version) | `schema_version` | `schema_version` (or envelope `version`) |
| `node_id` | `string` (`"bench-ZEL-RSKR3"`) | `node_id` (case preserved in payload) | `node_id` (topic uses lowercase `bench-zel-rskr3`; confirm mapping if API is case-sensitive) | `device_id` *(likely derived or matched against auth token)* |
| `ts` | `string` ISO-8601 UTC (`"2026-12-21T13:44:39Z"`) | `ts` (server also records `recorded_at` in `202` response) | `ts` | `ts` / `recorded_at` (UTC event timestamp) |
| `fw_version` | `string` (`"0.13.0"`) | `fw_version` | `fw_version` | `fw_version` (or device metadata block) |
| `sensors.temp_c` | `float` (`30.2`) | `sensors.temp_c` (queried as `temperature_c` on Day 9 `/telemetry/series?field=temperature_c`) | `sensors.temp_c` | `sensors.temp_c` / `metrics.temperature_c` *(confirm naming once spec publishes)* |
| `sensors.humidity_pct` | `float` (`64` / `55.0`) | `sensors.humidity_pct` | `sensors.humidity_pct` | `sensors.humidity_pct` / `metrics.humidity_pct` |
| `time_valid` | `bool` (`true`) | `time_valid` (client rejects `1970-01-01` if unsynced) | `time_valid` | `time_valid` (data-quality flag) |
| `sensor_valid` | `bool` (`true`) | `sensor_valid` (client drops `NaN` / out-of-range reads) | `sensor_valid` | `sensor_valid` (data-quality flag) |

### Server-Assigned Response / Metadata Fields (Day 8 Observed)

| Field | Example | Meaning |
|---|---|---|
| `status` | `"accepted"` | Server accepted payload (`HTTP 202`) |
| `protocol` | `"HTTPS"` | Ingest transport tag |
| `id` | `3104` | Server-assigned database record ID |
| `recorded_at` | `"2026-12-20T14:00:13+05:30"` | Server-side receipt timestamp |

## 4. Planned Authentication & Authorization Model

- **Current lab cohort (HTTP):** Each intern receives a portal-issued API key sent in header `X-Iot-Lab-Key: nil_...` (stored only in Git-ignored `secrets.h`). Local Mosquitto currently uses `allow_anonymous true` restricted to the local hotspot subnet.
- **Planned production (HTTP + MQTTS):**
  - **Per-device credentials:** Each node is expected to receive its own **API token or short-lived JWT** (`DEVICE_TOKEN`) from `careers.nexforz.com`, limiting blast radius if a single polyhouse ESP32 is compromised.
  - **Transport encryption:** TLS (`443/TCP` HTTPS and `8883/TCP` MQTTS) with root CA verification (replacing lab `setInsecure()` and plaintext `1883/TCP`).
  - **Broker ACLs:** Each device token is expected to be scoped strictly to its own topic subtree—publish only to `.../telemetry`, `.../status`, and `.../command/ack`; subscribe only to `.../command`—preventing cross-node spoofing or wildcard `#` snooping.
  - **Credential hygiene:** Keep tokens and Wi-Fi credentials in Git-ignored `secrets.h`, never in source files or serial logs (log only presence/length if debugging).

## 5. `CloudTransport` Abstraction

Application logic builds a validated `SensorBundle` v1 JSON payload once and hands it to a `CloudTransport*` interface (`firmware/cloud_transport.h`):

- **`IotLabHttpsTransport`:** Wraps Day 7–9 `HTTPClient` POST (`X-Iot-Lab-Key` / `DEVICE_TOKEN`) and `GET /api/iot-lab/v1/instance`.
- **`IotLabMqttTransport`:** Wraps Day 12–13 `PubSubClient` publish/subscribe, LWT status, and Day 18 TLS (`WiFiClientSecure` on `8883/TCP`).
- **`IotLabCoapTransport`:** Placeholder for Day 17 UDP CoAP/CoAPS sleepy-node transport.
