# Task 2 — Day 11: Mosquitto Local Broker Test

Local Eclipse Mosquitto (`2.1.4`) broker setup on Windows bound to `0.0.0.0:1883`, verified for localhost pub/sub, retained messages, and Wi-Fi LAN IP listener reachability ahead of Day 12 ESP32 `PubSubClient` integration.

## Deliverables

- **Broker Config:** `config/mosquitto.conf`
- **Firmware Secrets Template (`MQTT_BROKER`):** `firmware/secrets.example.h` (real `secrets.h` and any `passwd` files are Git-ignored)
- **Firewall & LAN Verification Notes:** `docs/firewall_and_lan.md`
- **Verification Screenshots:** `images/local_pubsub_demo.jpg`, `images/lan_reachability.jpg`

## Quick Start (PowerShell)

```powershell
# Start broker in foreground verbose mode
& "C:\Program Files\mosquitto\mosquitto.exe" -c "C:\mosquitto-lab\mosquitto.conf" -v

# Subscribe (localhost)
& "C:\Program Files\mosquitto\mosquitto_sub.exe" -h 127.0.0.1 -p 1883 -t "nexforz/polyhouse/#" -v

# Publish via Wi-Fi LAN IP
& "C:\Program Files\mosquitto\mosquitto_pub.exe" -h 10.101.179.66 -p 1883 -q 0 -t "nexforz/polyhouse/bench-zel-rskr3/status" -m "lan-check"
```

## Verified Results (2026-12-21)

- Broker `mosquitto version 2.1.4` loaded `C:\mosquitto-lab\mosquitto.conf` and opened an IPv4 listen socket on port `1883`.
- Local pub/sub on `127.0.0.1:1883` delivered both the QoS 0 `SensorBundle` v1 JSON telemetry (`31.5 C`, `55%`) and the retained `status online` message on reconnect.
- `Test-NetConnection -ComputerName 10.101.179.66 -Port 1883` returned `TcpTestSucceeded : True` (`InterfaceAlias : WiFi`), and the broker logged the 9-byte QoS 0 `lan-check` publish.
- `MQTT_BROKER` template recorded as `10.101.179.66` (recheck via `ipconfig` if the dynamic hotspot IP changes before Day 12).
- Cross-device inbound check from a second device on the subnet will be confirmed with the ESP32 on Day 12 (or via a phone MQTT app).
