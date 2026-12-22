# Polyhouse Field Deployment Pre-Flight Checklist

- **Node ID:** `bench-ZEL-RSKR3`
- **Target Firmware:** `v0.20.0` (NVS schema `v2`, `SensorBundle` `v1`)
- **Hardware:** ESP32-WROOM-32 + DHT11 (bench) / DHT22 (field) on `GPIO 27`
- **Inspector / Date:** `<YOUR_NAME>` / `2026-12-22`

| # | Category | Verification Item | Acceptance Criteria | Pass / Fail | Evidence / Notes |
|---|---|---|---|---|---|
| 1 | Firmware | Firmware version matches release tag | `fw_version: "0.20.0"` in Serial & MQTT | [x] Pass | Verified in `soak_test_5m.log` |
| 2 | Firmware | Production code free of insecure TLS bypass | `Select-String` / `grep` returns 0 hits | [x] Pass | Verified Day 18/19/20 |
| 3 | Firmware | `#define DEBUG` disabled in production build | `wifi_pass` & `mqtt_pass` redacted on `dump_config` | [x] Pass | Verified `<redacted, len=8>` |
| 4 | Firmware | NVS `polyhouse` schema version is `v2` | `config_version: 2`, valid `node_id` & `interval_s` | [x] Pass | `interval_s: 30` persisted |
| 5 | Firmware | Pre-OTA NVS `export_json` backed up | Non-secret JSON saved in fleet inventory | [x] Pass | Captured via `dump_config` |
| 6 | Firmware | `ArduinoOTA` password enforced (`>= 12` chars) | OTA rejects empty/placeholder password | [x] Pass | Verified Day 18 (`ota_policy.md`) |
| 7 | Network | Wi-Fi AP uses WPA2-PSK min (WPA3/EAP preferred) | No open guest SSID used for edge nodes | [x] Pass | WPA2-PSK lab AP (`Ghost S24 FE`) |
| 8 | Network | Static IP / DHCP reservation documented | Node IP & MAC logged in farm IP plan | [x] Pass | Broker `.66`, Node `.229` (lab) |
| 9 | Network | Wi-Fi site survey RSSI at install height | `RSSI >= -75 dBm` (target `>= -65 dBm`) | [ ] Pass / [ ] Fail | Fill L2–L4 in `wifi_rssi_survey.md` |
| 10 | Network | NTP UTC sync succeeds at boot | `time_valid: true`, year `>= 2024` before TLS | [x] Pass | `2026-12-22T14:24:20Z` in log |
| 11 | Network | Firewall allows outbound `8883/TCP` or `443/TCP` | No blocked packets on farm VLAN | [x] Pass | Lab `1883` + HTTPS `443` verified |
| 12 | MQTT/Sec | Per-device MQTT credentials & broker ACL active | Node writes only its own `telemetry`/`status`/`ack` | [x] Pass | Documented Day 18 (`acl.txt`) |
| 13 | MQTT/Sec | TLS Root CA cert (`ca_certs.h`) matches broker | Cert expiry checked; no insecure bypass | [x] Pass | Verified Day 18 HTTPS TLS |
| 14 | MQTT/Sec | MQTT LWT `online` / `offline` verified | Hard power cut flips `.../status` to `offline` | [x] Pass | Confirmed in `soak_test_5m.log` |
| 15 | MQTT/Sec | Command whitelist & `command_id` dedup verified | Duplicate or unknown cmd rejected cleanly | [x] Pass | Verified Day 13 / Day 19 |
| 16 | Physical | Enclosure rated ventilated **IP54** (or higher) | Protects against mist/90% RH condensation | [ ] Pass / [ ] Fail | `images/enclosure_labeled.jpg` |
| 17 | Physical | Conformal coating / desiccant evaluated | Added for permanent high-humidity bay installs | [ ] Pass / [ ] Fail | Optional on lab bench |
| 18 | Physical | Sensor isolated from ESP32 self-heating | DHT mounted at vent/shield, away from LDO | [ ] Pass / [ ] Fail | `images/enclosure_labeled.jpg` |
| 19 | Physical | Cable strain relief & drip loop installed | Pulling power/sensor cable cannot unseat pins | [ ] Pass / [ ] Fail | Zip-tie / gland check |
| 20 | Physical | USB programming port sealed after provisioning | Silicone plug / closed lid; power via gland | [ ] Pass / [ ] Fail | Post-provisioning step |
| 21 | Physical | Enclosure lid labeled with `node_id` & topic | Matches `bench-ZEL-RSKR3` & MQTT path | [ ] Pass / [ ] Fail | `images/enclosure_labeled.jpg` |
| 22 | Safety | Lightning / ESD grounding & surge protection | Metal scaffolding grounded; shielded PSU/surge | [ ] Pass / [ ] Fail | Farm electrical check |
| 23 | Testing | Working Serial log photographed before sealing | Boot, NTP, MQTT, and first payload captured | [ ] Pass / [ ] Fail | `images/serial_pre_seal.png` |
| 24 | Testing | Soak test passed (5 min bench; 24 h field target) | `0` Wi-Fi reconnects in 5 min, `<= 5%` DHT fail, flat heap | [x] Pass | `0` reconn, `0/12` fails, `214,992 B` |
| 25 | Ops | Maintenance window & `<15 min` spare swap ready | OTA outside peak misting; spare node pre-flashed | [x] Pass | `docs/rollback_runbook.md` |
