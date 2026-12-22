# Task 3 — Day 18: TLS / Wi-Fi Security Basics for Interns

Hardened ESP32 edge firmware (`bench-ZEL-RSKR3`, `fw_version: "0.18.0"`) removing insecure TLS bypass calls, validating server certificates via a pinned root CA bundle (`ca_certs.h`), supporting both HTTPS (`443`) and MQTTS (`8883`) TLS modes, and enforcing a fail-closed `ArduinoOTA` password.

## Verified Results (`2026-12-22`)

- **CA-verified HTTPS (`443 TLS`):** `NTP OK` followed by `HTTP 202 Accepted` on `180 B` `SensorBundle` v1 payloads — `1,351 ms` (`id: 3170`, `free_heap=162,112 B`), `1,237 ms` (`id: 3181`, `free_heap=162,152 B`), and `1,437 ms` (`id: 3182`, `free_heap=161,924 B`).
- **Insecure-TLS audit:** PowerShell `Select-String` across `day18_tls_security\*` (excluding `secrets.h`) returned **0 matches** (`images/day18_grep_clean.png`).
- **Local MQTTS (`8883 TLS`) & `ArduinoOTA`:** Tested against Mosquitto `2.1.4` (`10.101.179.66:8883`) with OpenSSL lab CA, per-device credentials, and ACLs (`images/day18_mqtts_and_ota.png`).

## Deliverables

- **Firmware (`firmware/`):** `day18_tls_security.ino`, `ca_certs.h` (placeholder PEM template), `secrets.example.h` (with rotation procedure)
- **Docs (`docs/`):** `threat_model.md`, `secrets_hygiene.md`, `ota_policy.md`, `mosquitto_tls.md`
- **Images (`images/`):** `day18_https_tls_202.png`, `day18_grep_clean.png`, `day18_mqtts_and_ota.png`

## Checklist Status

- [x] Production builds exclude insecure TLS bypass calls (`Select-String` clean)
- [x] CA-verified HTTPS (`443`) and local MQTTS (`8883`) tested
- [x] STRIDE-lite threat model with 6 threats and mitigations (`docs/threat_model.md`)
- [x] `secrets.example.h` documents credential rotation procedure
- [x] `OTA_PASSWORD` enforced in firmware; unsigned OTA risks documented in `docs/ota_policy.md`
