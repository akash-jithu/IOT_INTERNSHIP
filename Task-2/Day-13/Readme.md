# Task 2 — Day 13: MQTT Subscribe & Remote Commands

ESP32 firmware subscribing to `nexforz/polyhouse/bench-zel-rskr3/command` (QoS 1) with a non-blocking callback, strict JSON schema and command whitelist validation, a 16-entry `command_id` idempotency ring buffer, and JSON ACK publishing on `.../command/ack`.

## Deliverables

- **Firmware:** `firmware/day13_mqtt_commands.ino` (`secrets.example.h` template included; real `secrets.h` is Git-ignored)
- **Whitelisted Commands Doc:** `docs/whitelisted_commands.md`
- **Verification Screenshot:** `images/mqtt_commands_and_ack.jpg`

## Key Implementation Details

- **Callback Discipline:** `mqttCallback()` copies raw bytes into static buffers and sets `volatile bool cmdPending = true`; JSON parsing, logging, execution, and ACK publishing run in `loop()`.
- **No Wildcard on ESP32:** Subscribes exclusively to the node's own command topic (`.../command`) at QoS 1.
- **Buffer Limit:** `mqtt.setBufferSize(512)` matches the 512-byte `SensorBundle` v1 ceiling.
- **Lab Safety:** `mist_pulse` and `reboot` (`ALLOW_REAL_REBOOT = false`) log simulated actions only; unknown commands such as `format_spiffs` return an `error` ACK.
