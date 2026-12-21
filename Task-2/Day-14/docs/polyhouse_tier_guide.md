# Polyhouse Node Tier — Protocol Selection Guide

Selection rules for Nexforz polyhouse deployments linking Day 7–13 benchmarks to Day 15 (platform integration), Day 17 (CoAP), and Day 18 (TLS & security).

## Tier Recommendations

| Node Tier | Example Hardware & Power | Traffic Pattern | Recommended Protocol | Transport & Port (Prod) | Rationale |
|---|---|---|---|---|---|
| **Tier 1 — Live Edge Controller** | ESP32-WROOM-32 (`bench-ZEL-RSKR3`, DHT11/DHT22 + relays), mains/USB or solar+large LiFePO₄ | Telemetry every `60 s` + instant remote commands (`set_interval`, `mist_pulse`) + offline detection | **MQTT** (QoS 0 telemetry, QoS 1 commands, LWT `offline`) | **MQTTS `8883/TCP`** (fallback: **WSS `443/TCP`**) | Low overhead (`~564–680 KB/day` vs. `~6.5–10 MB/day` cold HTTPS), push commands, retained status, and LWT alerts |
| **Tier 2 — Bulk Archival / Config / Gateway** | Polyhouse Raspberry Pi/edge gateway, PC script, or ESP32 flushing queued offline SD/SPIFFS logs | Infrequent bulk log upload, config fetches, firmware OTA, historical charts | **HTTPS REST** | **`443/TCP`** (`POST /api/iot-lab/v1/telemetry`, `GET /telemetry/series`) | Stateless request/response, `202`/`422` validation codes, easy retries, universal firewall egress, built for range queries |
| **Tier 3 — Ultra-Constrained Sleepy Sensor** | Future soil-moisture / leaf-wetness node on CR2032 or Li-SOCl₂ cell, deep sleep | One small sample every `15–60 min`; rare downlink config | **CoAP over UDP** (Day 17 preview; consider CBOR payload later) | **CoAP `5683/UDP`** (lab) / **CoAPS DTLS `5684/UDP`** (prod) | No TCP handshake or keepalive drain; `~222 B` `NON` burst minimizes radio-on time; gateway bridges to MQTT/HTTPS |
| **Tier 4 — Strict-Firewall / Backup Path** | ESP32 behind cellular/ISP NAT blocking `8883/TCP`, or MQTT broker outage | Live path (WSS) or fallback upload when broker unreachable | **MQTT over WSS** (primary) or **HTTPS POST** (backup only) | **`443/TCP`** | Traverses outbound-only port `443` firewalls; HTTPS backup activates only after MQTT backoff fails to avoid duplicate samples |

## Quick Selection Rules

1. **Need instant push commands, fan-out to multiple dashboards, or LWT offline alerts on powered hardware?** Pick **MQTT** (`nexforz/polyhouse/{node_id}/...`).
2. **Sending bulk archival exports, fetching historical `/series` windows, or debugging via API Explorer?** Pick **HTTPS REST** (`443/TCP`).
3. **Node sleeps on a coin cell and only wakes to drop one reading?** Pick **CoAP over UDP** (bridged to the cloud broker/API through a mains-powered gateway).
4. **Never dual-publish the same sample on both MQTT and HTTPS** unless HTTPS is explicitly gated as a failover path when the MQTT broker is down (or the backend deduplicates on `(node_id, ts)`).

## Prep Checklist for Day 15 (Nexforz Platform) & Beyond

- Keep **`SensorBundle` v1** (`schema_version: 1`) unchanged across HTTP and MQTT so one ingest validator works for both.
- Standardize lowercase `node_id` in MQTT topics (`bench-zel-rskr3`) while documenting any case mapping if REST APIs use mixed case (`bench-ZEL-RSKR3`).
- Carry forward Day 18 security hardening: replace plaintext `1883` and `client.setInsecure()` with TLS certificate verification (`8883/TCP` or `443/TCP`), per-device credentials/ACLs, and strict command whitelists from Day 13.
