# Edge Node Config Schema (`polyhouse` NVS Namespace)

Configuration JSON contract for USB serial export/import (`dump_config` / `import_config`) and captive-portal provisioning (`http://192.168.4.1/`), backed by ESP32 NVS (`Preferences.h`, namespace **`polyhouse`**).

## Schema Keys & Defaults (`config_version: 2`)

| JSON Key | NVS Key (`<=15` chars) | Type | Default | Range / Constraints | Secret | Added In |
|---|---|---|---|---|---|---|
| `config_version` | `config_version` | `uint32` | `2` | `>= 1`; `v1` auto-migrates to `v2` | No | v1 |
| `node_id` | `node_id` | `string` | `"bench-ZEL-RSKR3"` | Non-empty, max `39` chars (lowercased in MQTT topics) | No | v1 |
| `wifi_ssid` | `wifi_ssid` | `string` | `""` | Non-empty, max `32` chars (empty triggers AP provisioning) | No | v1 |
| `wifi_pass` | `wifi_pass` | `string` | `""` | Max `64` chars; redacted on `dump_config` unless `#ifdef DEBUG` | **Yes** | v1 |
| `mqtt_host` | `mqtt_host` | `string` | `"10.101.179.66"` | Hostname or IPv4, max `64` chars | No | v1 |
| `mqtt_port` | `mqtt_port` | `uint16` | `1883` | `1..65535` (use `8883` with `mqtt_tls: true` in production) | No | v1 |
| `mqtt_tls` | `mqtt_tls` | `bool` | `false` | `true` uses `WiFiClientSecure` + `ca_certs.h` (fail-closed) | No | v1 |
| `mqtt_user` | `mqtt_user` | `string` | `""` | Max `32` chars (optional on local lab broker) | No | v1 |
| `mqtt_pass` | `mqtt_pass` | `string` | `""` | Max `64` chars; redacted on `dump_config` unless `#ifdef DEBUG` | **Yes** | v1 |
| `sample_interval_s` | `interval_s` | `uint32` | `60` | `30..3600` seconds; updated via MQTT `set_interval` | No | v1 |
| `temp_offset_c` | `temp_offset` | `float` | `0.0` | `-20.0..20.0` °C on `import_config`; added to DHT11 reading | No | v1 |
| `hum_offset_pct` | `hum_offset` | `float` | `0.0` | `-50.0..50.0` %RH on `import_config`; added to DHT11 reading | No | v1 |
| `co2_offset_ppm` | `co2_offset` | `float` | `0.0` | `-500.0..500.0` ppm on `import_config` (reserved for CO₂ sensors) | No | **v2** |

*ESP32 NVS restricts key names to 15 characters, so longer JSON keys (such as `sample_interval_s`) map to compact NVS keys (such as `interval_s`).*

## Sample Non-Secret Export JSON (`dump_config` -> `export_json`)

```json
{
  "config_version": 2,
  "node_id": "bench-ZEL-RSKR3",
  "wifi_ssid": "YOUR_WIFI_SSID",
  "mqtt_host": "10.101.179.66",
  "mqtt_port": 1883,
  "mqtt_tls": false,
  "mqtt_user": "",
  "sample_interval_s": 60,
  "temp_offset_c": 0,
  "hum_offset_pct": 0,
  "co2_offset_ppm": 0
}
```

## Schema Versioning & Migration (`v1 -> v2`)

- **Boot-time migration:** When `loadConfig()` reads `config_version == 1` in NVS, it preserves existing v1 credentials and `interval_s`, writes the default `co2_offset = 0.0`, and increments `config_version` to `2` in place.
- **Import migration:** Passing `"config_version": 1` to `import_config <json>` triggers the same upgrade to `v2` and resets `co2_offset_ppm` to `0.0`.
- **Pre-OTA backup workflow:** Before pushing a fleet OTA update that bumps `config_version`, record each node's `export_json` line from `dump_config` alongside its encrypted credential reference in your inventory so settings can be restored via `import_config` if a rollback or re-provision is needed.

## NVS (`Preferences`) vs. LittleFS

- **Preferences (NVS):** Chosen here because node settings are small scalar strings, integers, booleans, and floats, and ESP32's NVS driver handles flash wear leveling automatically.
- **LittleFS:** Better suited for larger JSON configuration documents or append-only offline telemetry queues (such as Day 16's `/queue.log` concept).

## Security Notes

- `wifi_pass` and `mqtt_pass` are omitted from `export_json` and printed as `<redacted, len=N>` during `dump_config` unless `#define DEBUG` is explicitly uncommented for local bench debugging.
- Leave `#define DEBUG` commented out in production builds.
- When `mqtt_tls` is `true`, `setupMqttClient()` checks `ca_certs.h` for a real PEM certificate and stays disconnected (fail-closed) if a placeholder remains.

## Interfaces & Commands

| Interface | Command / Action | Effect |
|---|---|---|
| Serial (`115200` baud, New Line) | `dump_config` | Prints all non-secret fields and `export_json` (`wifi_pass`/`mqtt_pass` redacted) |
| Serial (`115200` baud, New Line) | `import_config <json>` | Merges JSON fields into NVS while keeping omitted secrets; run `reboot` to apply network/MQTT/`node_id` changes |
| Serial (`115200` baud, New Line) | `factory_reset` | Clears NVS namespace `polyhouse` and restarts into AP provisioning |
| Serial (`115200` baud, New Line) | `reboot` | Restarts the ESP32 to load saved NVS settings |
| Hardware (`GPIO 0`) | Hold `BOOT` `5 s` while running | Clears NVS namespace `polyhouse` and restarts into AP provisioning (do not hold during reset/power-on) |
| Captive Portal AP | Join `Nexforz-Setup-XXXXXX` (pass `nexforz-setup`) -> `http://192.168.4.1/` | Saves form fields to NVS and reboots directly into STA mode |
| MQTT (`QoS 1`, idempotent) | `nexforz/polyhouse/{node_id_lower}/command` (`set_interval`, `get_status`) | `set_interval` (`30..3600` s) updates `interval_s` in NVS and publishes ACK on `.../command/ack` |

### Sample MQTT `set_interval` Payload & ACK

Command (`nexforz/polyhouse/bench-zel-rskr3/command`):

```json
{"command_id":"cfg-004","cmd":"set_interval","value":30}
```

Expected ACK (`nexforz/polyhouse/bench-zel-rskr3/command/ack`):

```json
{"command_id":"cfg-004","cmd":"set_interval","node_id":"bench-ZEL-RSKR3","status":"ok","detail":"interval updated and persisted to NVS","persisted":true,"sample_interval_s":30,"config_version":2}
```
