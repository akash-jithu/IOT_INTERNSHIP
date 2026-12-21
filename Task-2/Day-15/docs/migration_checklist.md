# Migration Checklist: Local Mosquitto Lab → Nexforz Staging / Production

Use this checklist when `careers.nexforz.com` announces live staging/production MQTT and HTTP ingest endpoints. Keep `#define NEXFORZ_PLATFORM` commented out until step 2 is ready.

## Pre-Migration Verification

- [ ] **Check portal announcements & endpoint contract:** Confirm active URLs via `GET https://careers.nexforz.com/api/iot-lab/v1/instance` (specifically whether HTTP ingest uses `/api/iot-lab/v1/telemetry` or `/api/v1/iot/telemetry`).
- [ ] **Confirm field-name & case mapping:** Verify whether `node_id` / `device_id` expects lowercase (`bench-zel-rskr3`) or mixed case (`bench-ZEL-RSKR3`), and whether temperature uses `temp_c` or `temperature_c`.
- [ ] **Provision per-device credential:** Generate/copy a unique `DEVICE_TOKEN` (API token or JWT) for `bench-ZEL-RSKR3` into local Git-ignored `secrets.h`.
- [ ] **Verify NTP sync before TLS:** Ensure `syncNTPTime()` succeeds before opening TLS sockets—X.509 certificate checks fail if the ESP32 clock sits at `1970-01-01`.

## Firmware & Security Cutover

- [ ] **Switch compile-time flag:** Uncomment `#define NEXFORZ_PLATFORM` in `platform_config.h` so `ACTIVE_HTTP_URL`, `ACTIVE_MQTT_HOST` (`careers.nexforz.com`), `ACTIVE_MQTT_PORT` (`8883`), `ACTIVE_MQTT_TLS` (`1`), and `ACTIVE_AUTH_TOKEN` (`DEVICE_TOKEN`) activate without rewriting app logic.
- [ ] **Enable TLS with CA verification:** Swap `WiFiClient` for `WiFiClientSecure` inside `IotLabMqttTransport`, load the root/server CA cert (`setCACert(...)`), and remove any lab `setInsecure()` calls (Day 18).
- [ ] **Check MQTT library & buffer size:** Confirm `setBufferSize(512)` covers the full `SensorBundle` v1 payload (~180–182 B) and command ACKs (~217–234 B). Evaluate migrating off `PubSubClient` 2.8 if outbound QoS 1 publishes or MQTT 5 properties are required.
- [ ] **Confirm LWT, reconnect backoff & command safety:** Retain Day 12 exponential backoff (`1 s → 30 s`), LWT (`offline`, QoS 1 retained), and Day 13 command whitelist + 16-slot `command_id` idempotency table. Keep `ALLOW_REAL_REBOOT = false` and relay simulation flags enabled until staging sign-off.
- [ ] **Disable plaintext `1883` dependency:** Confirm the farm/lab router allows outbound `8883/TCP` (fallback: MQTT over WebSockets TLS on `443/TCP`).

## Staging Test & Sign-Off

- [ ] **ACL positive test:** Device connects with `DEVICE_TOKEN`, publishes `SensorBundle` v1 to its own `.../telemetry`, subscribes to its own `.../command`, and completes an ACK round-trip on `.../command/ack`.
- [ ] **ACL negative test:** Attempt publishing/subscribing to another node's topic (`nexforz/polyhouse/polyhouse-99/...`) and confirm the broker denies access.
- [ ] **Bad-token & unknown-command test:** Verify revoked/invalid tokens are rejected (`CONNACK`/HTTP `401`) and `{"cmd":"format_spiffs"}` returns an `error` ACK.
- [ ] **Duplicate-upload check:** Ensure only one primary transport posts each sample (HTTP acts strictly as failover backup if MQTT is down).
- [ ] **Rollback path tested:** Confirm commenting out `#define NEXFORZ_PLATFORM` and re-flashing falls back cleanly to local Mosquitto (`10.101.179.66:1883`).
- [ ] **Complete portal Learning Exercises:** Run the HTTPS + MQTT + CoAP verification exercises in `careers.nexforz.com` once live.
