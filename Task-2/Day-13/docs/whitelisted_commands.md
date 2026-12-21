# Day 13 — Whitelisted Remote Commands & ACK Contract

- **Command Topic (Sub, QoS 1):** `nexforz/polyhouse/bench-zel-rskr3/command` (exact topic; no `#` wildcard on ESP32)
- **ACK Topic (Pub, QoS 0 via `PubSubClient`):** `nexforz/polyhouse/bench-zel-rskr3/command/ack`
- **Common Required Fields:**
  - `command_id` (`string`, `1–63` chars) — unique identifier checked against a 16-slot ring-buffer idempotency table
  - `cmd` (`string`) — must match an entry in the whitelist below

## Whitelisted Commands

| `cmd` | Parameters & Bounds | Action (Lab Firmware `0.13.0`) | Idempotent? |
|---|---|---|---|
| `set_interval` | `seconds` (`integer`, `30–3600`) | Updates runtime telemetry interval `publishIntervalMs` (default `60 s`) | Yes (`command_id` deduplicated) |
| `mist_pulse` | `duration_s` (`integer`, `1–60`) | Serial-log simulation only — no physical relay GPIO driven | Yes (`command_id` deduplicated) |
| `get_status` | None | Logs and returns uptime, Wi-Fi RSSI, active interval, and cached ID count | Yes (`command_id` deduplicated) |
| `reboot` | None | Serial-log simulation (`ALLOW_REAL_REBOOT = false` in lab) | Yes (`command_id` deduplicated) |

## Rejected Inputs

| Input Condition | ACK `status` | Firmware Action |
|---|---|---|
| Payload `>= 512` bytes | `error` | Dropped without parsing |
| Malformed JSON or non-object | `error` | Rejected before dispatch |
| Missing/invalid `command_id` or `cmd` | `error` | Rejected before dispatch |
| Duplicate `command_id` (already accepted) | `duplicate_ignored` | Execution skipped; state unchanged |
| Out-of-range or wrong-type parameter | `error` | Rejected; state unchanged |
| Non-whitelisted `cmd` (e.g. `format_spiffs`) | `error` | Rejected safely without execution |

## Sample ACK Payload

```json
{
  "schema_version": 1,
  "node_id": "bench-ZEL-RSKR3",
  "command_id": "cmd-001",
  "cmd": "set_interval",
  "status": "ok",
  "message": "interval updated from 60 s to 120 s",
  "interval_s": 120,
  "ts": "2026-12-21T13:15:00Z",
  "time_valid": true
}
