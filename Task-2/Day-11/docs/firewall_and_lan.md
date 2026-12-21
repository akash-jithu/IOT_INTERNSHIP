# Windows Firewall & LAN Reachability (Mosquitto Port 1883)

## Network Setup

- **Host OS:** Windows (PowerShell)
- **Broker:** Eclipse Mosquitto `2.1.4` (`C:\Program Files\mosquitto\mosquitto.exe`)
- **Config:** `C:\mosquitto-lab\mosquitto.conf` with `listener 1883 0.0.0.0` (required in Mosquitto 2.x because the default config only listens on `127.0.0.1`)
- **Auth Mode (Lab Only):** `allow_anonymous true` on the local hotspot subnet
- **Broker LAN IPv4 (2026-12-21):** `10.101.179.66` (ESP32 subnet `10.101.179.x`; earlier ESP32 IP was `10.101.179.229`)

> Mobile hotspots typically assign dynamic IPv4 addresses. Re-run `ipconfig` and update `MQTT_BROKER` in local `secrets.h` if the laptop's IP changes before Day 12. (Ignore virtual adapter addresses such as `192.168.80.1` with no default gateway.)

## Windows Defender Firewall Rule

Run in **PowerShell as Administrator** to permit inbound MQTT TCP `1883` strictly from the local subnet (covers both Private and Public hotspot profiles):

```powershell
New-NetFirewallRule -DisplayName "Mosquitto MQTT Broker (TCP 1883)" `
  -Direction Inbound -Protocol TCP -LocalPort 1883 `
  -Action Allow -Profile Private,Public -RemoteAddress LocalSubnet
```

Verify the rule:

```powershell
Get-NetFirewallRule -DisplayName "Mosquitto MQTT Broker (TCP 1883)" |
  Format-Table DisplayName, Enabled, Direction, Action, Profile
```

*(Windows Firewall often blocks inbound ICMP `ping` replies even when TCP `1883` is allowed, so `Test-NetConnection` or an MQTT client check is more reliable than `ping`.)*

Optional ICMPv4 echo rule if `ping` from another device is needed during debugging:

```powershell
New-NetFirewallRule -DisplayName "Allow ICMPv4-In (Local Lab)" `
  -Protocol ICMPv4 -IcmpType 8 -Direction Inbound `
  -Action Allow -Profile Private,Public -RemoteAddress LocalSubnet
```

## Verification Results (2026-12-21)

1. **Localhost pub/sub & retained replay (`127.0.0.1:1883`):**
   ```powershell
   & "C:\Program Files\mosquitto\mosquitto_sub.exe" -h 127.0.0.1 -p 1883 -t "nexforz/polyhouse/#" -v
   ```
   Received QoS 0 `SensorBundle` v1 JSON telemetry (`temp_c: 31.5`, `humidity_pct: 55`) and retained `nexforz/polyhouse/bench-zel-rskr3/status online`. Reconnecting `mosquitto_sub` replayed `status online` immediately without republishing.

2. **TCP port probe on Wi-Fi LAN IP:**
   ```powershell
   Test-NetConnection -ComputerName 10.101.179.66 -Port 1883
   ```
   Returned `TcpTestSucceeded : True` (`InterfaceAlias : WiFi`, `SourceAddress : 10.101.179.66`). Broker logged the incoming TCP probe from `10.101.179.66:60227`.

3. **QoS 0 publish via Wi-Fi LAN IP:**
   ```powershell
   & "C:\Program Files\mosquitto\mosquitto_pub.exe" -h 10.101.179.66 -p 1883 -q 0 -t "nexforz/polyhouse/bench-zel-rskr3/status" -m "lan-check"
   ```
   Broker logged client `auto-37431A7A-EDFB-65C0-03FF-6ABF7C7EA827` from `10.101.179.66:63657`, `PUBLISH` (`d0, q0, r0, m0`, 9 bytes) to `nexforz/polyhouse/bench-zel-rskr3/status`, and clean `DISCONNECT`.

4. **Cross-device inbound check (Day 12 / optional phone test):**
   Because the probe and publish above originated from `10.101.179.66` itself, confirm one connection from a separate device on the same hotspot (phone MQTT app or ESP32 `PubSubClient` on Day 12) and check that its IP appears in the Mosquitto broker log.
