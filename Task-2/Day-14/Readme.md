# Task 2 — Day 14: HTTP REST vs. MQTT vs. CoAP Trade-offs

Protocol comparison matrix, bytes-on-wire analysis of the actual Day 8–13 `SensorBundle` v1 JSON payload (`179–180 B`), farm firewall/NAT port notes, and polyhouse node-tier selection guide linking into Day 15 (Nexforz platform integration) and Day 17 (CoAP).

## Deliverables

- **Protocol Trade-offs Matrix, Wire-Byte Analysis & Firewall Notes:** `docs/protocol_tradeoffs.md`
- **Polyhouse Node-Tier Selection Guide:** `docs/polyhouse_tier_guide.md`

## Key Highlights

- **Primary Telemetry + Commands (Mains ESP32):** MQTT (`~308 B` steady-state packet + ACK; `~564–680 KB/day` with 30 s keepalive) beats cold per-minute HTTPS POST (`~4.5–7.0 KB/event`; `~6.5–10.1 MB/day`).
- **Archival / Queries / API Explorer:** HTTPS REST (`443/TCP`) remains best for historical `/telemetry/series` fetches, bulk exports, and debugging (`949–1214 ms` measured on Day 9).
- **Sleepy Battery Nodes (Day 17 Preview):** CoAP over UDP (`~222 B` `NON` datagram, no TCP handshake or keepalive) suits CR2032/deep-sleep soil-moisture sensors bridged through a gateway.
- **Anti-Duplication Rule:** Use one primary transport per sample; keep the second strictly as a failover backup path or separate server-side bridge.
