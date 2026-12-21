# Task 2 — Day 15: Nexforz IoT Platform Architecture Preview

Architecture preview, `SensorBundle` v1 field-mapping draft, Mosquitto-to-production migration checklist, and compile-verified `CloudTransport` stubs preparing `bench-ZEL-RSKR3` firmware for future `careers.nexforz.com` fleet endpoints.

> **Endpoint Availability Notice:** Dedicated fleet HTTP and MQTTS endpoints are **coming to `careers.nexforz.com` and are not yet live** in this cohort. Monitor portal announcements and check `GET /api/iot-lab/v1/instance` to confirm active endpoints before enabling `#define NEXFORZ_PLATFORM`.

## Deliverables

- **Architecture Diagram, Field Mapping & Auth Model:** `docs/nexforz_platform_preview.md`
- **Lab → Staging/Production Migration Checklist:** `docs/migration_checklist.md`
- **Firmware Stub & Headers:**
  - `firmware/platform_config.h` (`#ifdef NEXFORZ_PLATFORM` toggle between local Mosquitto `1883` and future `careers.nexforz.com:8883`)
  - `firmware/cloud_transport.h` (`CloudTransport` base class + `IotLabHttpsTransport`, `IotLabMqttTransport`, `IotLabCoapTransport`)
  - `firmware/day15_platform_stub.ino` (Serial demo exercising all three transport stubs on an `182 B` `SensorBundle` v1 sample)
  - `firmware/secrets.example.h` (placeholder template; real `secrets.h` is Git-ignored)
- **Serial Verification Screenshots:**
  - `images/day15_stub_lab_mode.jpg` (`NEXFORZ_PLATFORM` undefined — local Mosquitto `1883`)
  - `images/day15_stub_platform_mode.jpg` (`NEXFORZ_PLATFORM` defined — `careers.nexforz.com:8883` TLS placeholder)

## Portal Follow-Up

- Complete the **Learning Exercises** in `careers.nexforz.com` for HTTPS + MQTT + CoAP verification.
- Re-check `GET /api/iot-lab/v1/instance` and portal announcements before cutting over from local Mosquitto.
