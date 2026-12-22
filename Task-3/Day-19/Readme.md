# Task 3 — Day 19: Edge Node Configuration Management

Reusable ESP32 NVS configuration module (`bench-ZEL-RSKR3`, `fw_version: "0.19.0"`, namespace `polyhouse`) that replaces hardcoded `secrets.h` credentials with persistent NVS storage, captive-portal AP provisioning, `config_version` migration (`v1 -> v2`), MQTT `set_interval` persistence, a 5-second `GPIO 0` (`BOOT`) factory reset, and redacted `dump_config` serial export.

## Deliverables

- **Firmware (`firmware/`):**
  - `day19_config_manager.ino` — Captive-portal AP provisioning (`Nexforz-Setup-XXXXXX`), MQTT telemetry and QoS 1 idempotent `set_interval` handler, 5 s `BOOT` factory reset, and USB serial CLI
  - `config_manager.h` — Reusable `Preferences` module with `v1 -> v2` schema migration and `#ifdef DEBUG` secret redaction
  - `ca_certs.h` — Placeholder Root CA PEM header (required only when `mqtt_tls=true`)
- **Documentation (`docs/`):**
  - `config_schema.md` — Complete JSON/NVS key table, defaults, constraints, `v1 -> v2` migration rules, and pre-OTA backup workflow
- **Verification Captures (`images/`):**
  - `day19_provisioning_ap.png` — Captive portal form at `http://192.168.4.1/`
  - `day19_dump_and_interval.png` — `dump_config` (redacted secrets) and `set_interval=30` persisted across power cycle
  - `day19_factory_reset.png` — 5 s `BOOT` hold clearing NVS and returning to AP fallback

## Verified Progress (`2026-12-22`)

- **Blank-node AP provisioning fallback:** Booted with empty NVS, logged `[CFG] NVS empty — entering provisioning fallback`, and opened `AP SSID : Nexforz-Setup-d8cbb0` (`Portal URL : http://192.168.4.1/`).
- **NVS write & `dump_config` redaction:** Saved config via `import_config` (`[CFG] Saved to NVS 'polyhouse' (config_version=2, interval_s=60)`). `dump_config` printed `config_version: 2`, `node_id: bench-ZEL-RSKR3`, `mqtt_host: 10.101.179.66`, `mqtt_port: 1883`, `mqtt_tls: false`, `sample_interval_s: 60`, calibration offsets (`0.00`, `0.00`, `0.0`), and `export_json`, while redacting `wifi_pass` (`<redacted, len=8>`) and `mqtt_pass` (`<redacted, len=0>`).
- **MQTT broker test (`1883/TCP`):** Local Mosquitto accepted QoS 1 `set_interval` test publishes (`57 bytes`, `PUBACK rc0`); rebooting the ESP32 out of provisioning mode is the remaining step before confirming live `ACK` and power-cycle persistence.

## MQTT Test Command (`set_interval`)

Use `-s` (stdin) in Windows PowerShell 5.1 so inner JSON double quotes are preserved:

```powershell
'{"command_id":"cfg-004","cmd":"set_interval","value":30}' |
  & "C:\Program Files\mosquitto\mosquitto_pub.exe" -h 10.101.179.66 -p 1883 -q 1 `
    -t "nexforz/polyhouse/bench-zel-rskr3/command" -s
```

## Checklist Status

- [x] Blank-node empty-NVS provisioning fallback observed (`Nexforz-Setup-d8cbb0`)
- [x] `docs/config_schema.md` documents all keys, NVS mappings, defaults, and migration
- [x] USB serial `dump_config` prints non-secret fields and `export_json` (secrets redacted)
- [ ] Config persists across reboot (reboot out of provisioning mode / SSID change verified)
- [ ] MQTT `set_interval` updates NVS and survives full power cycle (`images/day19_dump_and_interval.png`)
- [ ] 5 s `BOOT` factory reset clears NVS and returns to AP provisioning (`images/day19_factory_reset.png`)
- [ ] Captive portal screenshot captured (`images/day19_provisioning_ap.png`)
