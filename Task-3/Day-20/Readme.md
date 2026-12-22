# Task 3 — Day 20: Field Deployment Checklist & Soak Test

Production readiness package for `bench-ZEL-RSKR3` (`fw_version: "0.20.0"`, ESP32-WROOM-32 + DHT11 on `GPIO 27`) covering a 25-item pre-flight deployment checklist, Wi-Fi RSSI site survey, MQTT LWT verification, ventilated IP54 mock enclosure setup, 5-minute compressed bench soak test on USB power bank, and rollback/swap runbook.

## Verified Soak Test Highlights (`2026-12-22`)

- **Run Window:** `19:54:36+05:30` → `19:59:19+05:30` (`300 s` auto-stop via `mosquitto_sub -W 300`, `uptime_s: 39` → `339`, 11 logged `diag` cycles at `30 s` NVS cadence)
- **Connectivity:** `0` Wi-Fi reconnects, `1` MQTT connect (zero drops), RSSI `-11 dBm` to `-55 dBm`
- **Sensor Reliability:** `0 / 12` failed DHT reads (`0.0%`, threshold `<= 5.0%`), steady `25.8–26.2 °C` and `38–39%` RH
- **Memory Stability:** `free_heap` started at `214,684 B` and held flat at `214,992 B` (`min_free_heap: 212,004 B`)
- **LWT Verification:** Confirmed `nexforz/polyhouse/bench-zel-rskr3/status` transitioned `offline` (`19:50:12+05:30`) → `online` (`19:54:36+05:30`)

## Deliverables

- **Firmware (`firmware/`):** `day20_soak_node.ino`, `config_manager.h`, `ca_certs.h`
- **Docs (`docs/`):**
  - `field_deployment_checklist.md` (25 pre-flight items with Pass/Fail & evidence columns)
  - `wifi_rssi_survey.md` (RSSI site survey table & lab IP plan)
  - `soak_test_report.md` (measured soak metrics vs. field approval thresholds)
  - `rollback_runbook.md` (OTA rollback, NVS reset, USB reflash, `<15 min` spare swap)
- **Logs (`logs/`):** `soak_test_5m.log`
- **Images (`images/`):** `serial_pre_seal.png`, `lwt_online_offline.png`, `enclosure_labeled.jpg`

## Checklist Status

- [x] Field deployment checklist markdown with 25 items (`docs/field_deployment_checklist.md`)
- [x] 5-minute compressed bench soak test passed and logged (`logs/soak_test_5m.log`, `docs/soak_test_report.md`)
- [x] MQTT LWT `online` / `offline` transitions verified
- [x] Rollback runbook completed (`docs/rollback_runbook.md`)
- [x] Wi-Fi RSSI table populated for L2–L4 install locations (`docs/wifi_rssi_survey.md`)
- [x] Pre-seal Serial screenshot, LWT screenshot, and labeled enclosure photo saved in `images/`
