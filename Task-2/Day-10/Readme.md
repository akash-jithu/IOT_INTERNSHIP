# Task 2 — Day 10: MQTT Protocol & Pub/Sub Mental Model

Conceptual design and CLI verification of MQTT publish/subscribe messaging for the Nexforz polyhouse fleet (`nexforz/polyhouse/{node_id}/...`), preparing for Mosquitto and ESP32 `PubSubClient` integration on Days 11–13.

## Deliverables

- **MQTT Concepts, QoS & LWT Doc:** `docs/mqtt_concepts.md`
- **Polyhouse Topic Hierarchy (3+ Nodes):** `docs/mqtt_topics.md`
- **CLI Demo Screenshot:** `images/mosquitto_cli_demo.png`

## Verification Checklist

- [x] Broker vs. client mental model explained in own words (`docs/mqtt_concepts.md`)
- [x] Topic tree diagram for 3+ lowercase node IDs (`docs/mqtt_topics.md`)
- [x] `mosquitto_sub` / `mosquitto_pub` demo captured in terminal screenshot (`images/mosquitto_cli_demo.png`)
- [x] QoS 0 vs. QoS 1 comparison table for telemetry vs. commands (`docs/mqtt_concepts.md`)
- [x] LWT offline-node alert workflow documented (`docs/mqtt_concepts.md`)
