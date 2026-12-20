# Task 2 — Day 7
## IoT Lab Integration – HTTPS Telemetry

Day 7 focused on integrating the ESP32 with the IoT Lab platform to transmit temperature and humidity readings from the DHT22 sensor using secure HTTPS communication.

### Objectives
- Connect ESP32 to Wi-Fi.
- Read temperature and humidity from DHT22.
- Format sensor readings as JSON.
- Send telemetry using HTTPS POST.
- Authenticate requests using an IoT Lab API key.
- Handle HTTP responses and transmission errors.
- Verify successful telemetry delivery.

### Work Done
- Established Wi-Fi connectivity.
- Integrated DHT22 sensor readings.
- Implemented JSON-based telemetry.
- Configured secure HTTPS communication.
- Added API-key authentication.
- Implemented HTTP response monitoring.
- Verified successful telemetry acceptance by the server.

### Sample Telemetry

```json
{
  "device_id": "bench-ZEL-RSKR3",
  "temperature_c": 31.8,
  "humidity_pct": 52
}
```

### Successful Output

```text
Sending telemetry...
WiFi connected

Opening HTTPS connection...

HTTP response: 202
SUCCESS: Telemetry accepted
```

### Result

The ESP32 successfully transmitted temperature and humidity data to the IoT Lab platform using HTTPS. The server returned HTTP `202 Accepted`, confirming that the telemetry was received and accepted for processing.

**Day 7 — IoT Lab Integration — Completed ✅**
