# Nexforz IoT Lab API Reference (`bench-ZEL-RSKR3`)

- **Base URL:** `https://careers.nexforz.com/api/iot-lab/v1`
- **Device ID (`node_id` / `device_id`):** `bench-ZEL-RSKR3`
- **Hardware:** ESP32-WROOM-32 + DHT11 (`GPIO 27`)
- **Authentication Header:** `X-Iot-Lab-Key: nil_...` (stored only in local Git-ignored `secrets.h`)
- **Publish Cadence:** `60 seconds` (`POST_INTERVAL_MS = 60000`)

## Endpoints

| Method | Path | Purpose |
|---|---|---|
| `GET` | `/instance` | Discover active IoT Lab endpoints |
| `POST` | `/telemetry` | Ingest a `SensorBundle` v1 JSON payload (`202 Accepted` + record `id`) |
| `GET` | `/telemetry/latest` | Fetch the most recent telemetry record |
| `GET` | `/telemetry/series?field=temperature_c&limit=24` | Fetch historical time-series samples for charting |

## `SensorBundle` v1 Payload (POST `/telemetry`)

```json
{
  "schema_version": 1,
  "node_id": "bench-ZEL-RSKR3",
  "ts": "2026-12-22T06:45:00Z",
  "fw_version": "0.16.0",
  "sensors": {
    "temp_c": 30.5,
    "humidity_pct": 60.0
  },
  "time_valid": true,
  "sensor_valid": true
}
