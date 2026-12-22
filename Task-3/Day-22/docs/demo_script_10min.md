#  10-Minute Capstone Demo Script (`bench-ZEL-RSKR3`)

**Prep Before Starting (2 min prior):**
- Keep the USB serial cable plugged in for the first half (`ENABLE_DEEP_SLEEP = 0`), with the USB power bank on the desk ready for the deep-sleep switch.
- Have 4 windows open side-by-side: **Arduino Serial Monitor**, **PowerShell (`mosquitto_sub`)**, **Nexforz IoT Lab Dashboard**, and **Day 21 HTML Wireframe (`dashboard_wireframe.html`)**.

## Minute-by-Minute Runbook

| Time | Segment | Live Action / Talking Points | Proof Shown |
|---|---|---|---|
| **0:00 – 1:30** | **1. Architecture & Hardware** | Introduce `bench-ZEL-RSKR3` (ESP32-WROOM-32 + DHT11 on GPIO 27 inside labeled enclosure). Walk through the 6-layer diagram in `README.md` (`Board -> Sensors -> Time -> Config -> Transport -> Sleep`). | `README.md` diagram + physical enclosure |
| **1:30 – 3:30** | **2. NVS Config & Security Hygiene** | Run `dump_config` in Serial Monitor. Highlight schema `v2` (`polyhouse` namespace), redacted `wifi_pass`, zero insecure TLS bypass calls, CA-verified HTTPS/MQTTS, and passworded `ArduinoOTA`. | Serial Monitor `dump_config` output |
| **3:30 – 5:30** | **3. Live Telemetry & Remote Command** | Show `SensorBundle` v1 JSON (`fw_version: "1.0.0"`) arriving in `mosquitto_sub` and IoT Lab Dashboard. Send `set_interval` via `mosquitto_pub`, show QoS 1 ACK (`"persisted":true`), and reboot to prove NVS persistence. | `mosquitto_sub` + Serial `[ACK]` + Dashboard |
| **5:30 – 7:00** | **4. Deep Sleep & Power Efficiency** | Show `ENABLE_DEEP_SLEEP = 1` capture (`images/capstone_deep_sleep.png`) or live wake cycle: **`4,796 ms`** active publish window (`< 10 s` target), `~55 s` deep sleep, RTC-preserved counters, and LWT sleep behavior. Reference Day 17 power budget. | Serial `[SLEEP]` timing + `deep_sleep_benchmark.md` |
| **7:00 – 8:30** | **5. Deployment Results & Dashboard UX** | Walk through 10 min compressed deployment metrics (`deployment_log_report.md`, `logs/deployment_10m.log`), Day 20 LWT `online`/`offline` verification, and Day 21 Desktop + 375 px Mobile wireframe (85–92% mushroom RH band & hysteresis). | `dashboard_wireframe.html` + `deployment_log_report.md` |
| **8:30 – 10:00** | **6. Production Readiness & Q&A** | Explain `#define NEXFORZ_PLATFORM 1` switch for `careers.nexforz.com`, `< 15 min` scaffolding spare swap (Day 20 rollback runbook), and take mentor questions. | `cloud_transport.h` + `rollback_runbook.md` |
