# Edge Node Rollback & Field Swap Runbook

Use this runbook when a polyhouse node (`bench-ZEL-RSKR3`) stops publishing telemetry, flips LWT to `offline`, or enters a boot/crash loop after a config change or OTA update.

## 1. Quick Triage (Before Climbing Scaffolding)

1. Check `nexforz/polyhouse/bench-zel-rskr3/status` (LWT `offline` vs. `online`).
2. Check if neighboring nodes are also offline (if yes, troubleshoot farm Wi-Fi AP, power breaker, or Mosquitto broker first).
3. Send `{"command_id":"triage-01","cmd":"get_status"}` on `.../command` — if ACK returns, the node is alive and only the sensor or interval may be misconfigured.

## 2. Rollback Option A — Prior OTA Partition (Dual-App Partition)

When deployed with ESP-IDF / Arduino dual OTA partitions (`ota_0` / `ota_1`):
- **Automatic rollback:** If `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE` is active and the new firmware crashes or fails health checks before calling `esp_ota_mark_app_valid_cancel_rollback()`, the bootloader automatically reverts to the previous working partition on next reboot.
- **Manual OTA re-push:** Push the last known-good signed/verified binary (e.g., `v0.19.0`) over the maintenance VLAN using the documented `OTA_PASSWORD`.

## 3. Rollback Option B — NVS Factory Reset (Bad Wi-Fi / MQTT Config)

1. Power the node and wait 5 seconds past boot.
2. Hold the **`BOOT` (`GPIO 0`)** button for **5 seconds** (or send `factory_reset` over USB Serial at `115200` baud).
3. Confirm the node wipes NVS namespace `polyhouse` and broadcasts `Nexforz-Setup-XXXXXX`.
4. Connect to `http://192.168.4.1/` (or use `import_config <backup_json>` over USB) to restore the pre-OTA backup config and reboot.

## 4. Rollback Option C — USB Reflash (Corrupted Firmware / Unresponsive Node)

1. Disconnect the node from scaffolding power and bring it to the bench (or connect laptop via USB).
2. Open the last known-good release tag in Git (e.g., `Task-3/Day-19/firmware/day19_config_manager.ino`).
3. Hold `BOOT` only if auto-reset fails, flash via Arduino IDE (`ESP32 Dev Module`, `115200` baud), and verify `dump_config` + `HTTP 202` / `MQTT CONNECTED` in Serial Monitor.

## 5. Spare Node Swap Procedure (`< 15 Minutes` on Scaffolding)

Keep one pre-flashed, bench-tested spare ESP32 in the farm kit:

| Step | Action | Target Time |
|---|---|---|
| 1 | Disconnect power and sensor plug on failed unit; unclip enclosure from scaffolding | `3 min` |
| 2 | Mount pre-flashed spare enclosure; connect sensor plug & power with drip loop | `3 min` |
| 3 | Provision spare via `http://192.168.4.1/` with target `node_id` & credentials (or pre-loaded NVS) | `4 min` |
| 4 | Confirm `.../status` = `online` and valid `SensorBundle` payload on dashboard / `mosquitto_sub` | `3 min` |
| 5 | Label failed unit with date/symptom for bench teardown and root-cause analysis | `2 min` |

## 6. Maintenance Window Policy

- Schedule OTA updates, certificate rotations, and broker restarts **outside peak misting/irrigation cycles** (e.g., before `07:00` or after `20:00` IST).
- Always back up `export_json` (`dump_config`) before any OTA that increments `config_version`.
- Soak-test new firmware on 1 canary node before rolling out to all polyhouse bays.
