# Task 3 — Day 17: CoAP Introduction & Constrained Devices

Conceptual CoAP overview (RFC 7252), verified Nexforz portal CoAP Resources walkthrough, polyhouse sensor use-case matrix (CoAP vs. MQTT), `60 s` / `~55 s` deep-sleep wake-cycle power budget, and integration plan linking into Day 22 deep-sleep capstone work.

## Deliverables

- **CoAP Overview (`CON`/`NON`/`OBSERVE`, verified portal resources, ESP-IDF `esp_coap` note, firewall rules):** `docs/coap_intro.md`
- **Polyhouse Use-Case Matrix (CoAP vs. MQTT):** `docs/coap_use_cases.md`
- **Deep-Sleep Power Budget & Day 22 Integration Plan:** `docs/power_budget_coap_vs_mqtt.md`
- **Portal Demo Capture:** `images/coap_demo.png` (Nexforz IoT Learning Platform — **CoAP Resources** module)

## Verified Portal Demo (`2026-12-22`)

- **Module:** Nexforz Industrial IoT Learning Platform → **CoAP Resources** (`NODE 66`, `47 samples`, `LAB 44%`)
- **Simulated Endpoint:** `GET https://careers.nexforz.com/api/iot-lab/v1/coap/sensors/temp` with `X-Iot-Lab-Key`
- **Observed Response:** `"protocol": "CoAP"`, `"code": "2.05 Content"`, `"temperature_c": 22.5`, `"humidity_pct": 88`, `"resource": "/sensors/temp"`, `"method": "GET"`

## Checklist Status

- [x] Written CoAP overview with `CON`, `NON`, and `OBSERVE` definitions (`docs/coap_intro.md`)
- [x] Use-case doc mapping polyhouse sensors to CoAP vs. MQTT (`docs/coap_use_cases.md`)
- [x] Power budget estimate table comparing MQTT vs. CoAP wake cycles (`docs/power_budget_coap_vs_mqtt.md`)
- [x] Portal CoAP Resources demo screenshot (`images/coap_demo.png`)
- [x] Linked to Day 22 deep-sleep capstone integration plan (`docs/power_budget_coap_vs_mqtt.md`)

## Notes

- No new Arduino wiring or firmware upload was required for Day 17; `bench-ZEL-RSKR3` continues using HTTPS/MQTT sketches from Days 12–16 while CoAP is modeled conceptually ahead of Day 22.
- The portal exposes CoAP-style paths over HTTPS for browser testing; production sleepy-node deployments use native UDP CoAP (`5683`) or DTLS CoAPS (`5684`) via ESP-IDF `esp_coap`.
