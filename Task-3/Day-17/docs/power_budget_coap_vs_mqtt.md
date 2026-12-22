# Wake-Cycle Power Budget: CoAP vs. MQTT (60 s Cycle)

Illustrative single-node charge estimate for a **60-second total cycle** (`~55.0–57.4 s` deep sleep + active wake) at **3.3 V**. Values are approximate engineering estimates; actual ESP32 / ESP8266 board figures vary substantially with Wi-Fi signal strength, DHCP vs. static IP, router timing, and voltage-regulator quiescent current.

## Assumptions

- **Supply / battery reference:** `3.3 V`, **`2,000 mAh`** nominal Li-ion / LiFePO₄ cell (80% usable ≈ `1,600 mAh`). *(ESP32/ESP8266 Wi-Fi TX bursts of ~180–240 mA generally require bulk decoupling or Li-ion/LiFePO₄/AA cells rather than a bare CR2032 coin cell.)*
- **Cycles per day:** `1,440` (`60 s` period; `mAh/day = mAs_per_cycle × 1440 / 3600 = mAs_per_cycle × 0.4`).
- **Common wake phases:**
  - Wi-Fi association (fast reconnect / static IP): **`2.0 s` @ `100 mA` = `200 mAs`**
  - Sensor read (DHT11 / DHT22): **`0.5 s` @ `40 mA` = `20 mAs`**
- **Deep sleep baseline:** **`0.015 mA` (`15 µA`)** — bare module / low-Iq board estimate. *(Standard DevKit boards with always-on USB-UART bridges and AMS1117 LDOs often draw `~0.5–10 mA` in deep sleep, which typically reduces battery life sharply compared to the table below.)*

## Wake-Cycle Energy Comparison (`60 s` Period, `~180 B` `SensorBundle` v1)

| Mode (Protocol & Session) | Protocol Phase (Est.) | Active Time | Deep Sleep Time | Sleep Charge | Total / Cycle | Avg Current | Est. Daily Draw | Est. Days (`2,000 mAh` Nominal) |
|---|---|---|---|---|---|---|---|---|
| **CoAP `NON` (UDP `5683`, cold wake)** | `0.1 s` @ `120 mA` (`12 mAs`) | `2.6 s` | `57.4 s` | `~0.86 mAs` | **`~232.9 mAs`** | **`~3.88 mA`** | **`~93.1 mAh/day`** | **`~21.5 days`** |
| **CoAP `CON` (UDP `5683`, + ACK)** | `0.2 s` @ `100 mA` (`20 mAs`) | `2.7 s` | `57.3 s` | `~0.86 mAs` | **`~240.9 mAs`** | **`~4.01 mA`** | **`~96.3 mAh/day`** | **`~20.8 days`** |
| **MQTT QoS 0 (TCP `1883`, cold wake)** | `1.0 s` @ `120 mA` (`120 mAs`) | `3.5 s` | `56.5 s` | `~0.85 mAs` | **`~340.8 mAs`** | **`~5.68 mA`** | **`~136.3 mAh/day`** | **`~14.7 days`** |
| **MQTTS QoS 0 (TLS `8883`, cold wake)** | `2.5 s` @ `130 mA` (`325 mAs`) | `5.0 s` | `55.0 s` | `~0.83 mAs` | **`~545.8 mAs`** | **`~9.10 mA`** | **`~218.3 mAh/day`** | **`~9.2 days`** |
| **Always-on MQTT (no sleep, ref.)** | Continuous idle + keepalive | `60.0 s` | `0 s` | `0 mAs` | **`~3,000 mAs`** | **`~50.0 mA`** | **`~1,200 mAh/day`** | **`~1.7 days`** |

*(At `~55 s` deep sleep, cold-wake **CoAP `NON`** uses roughly **`~32%` less charge per cycle** than plaintext **MQTT TCP `1883`**, and **`~57%` less** than cold-wake **MQTTS TLS `8883`**. Stretching the interval from `60 s` to `15 min` (96 wakes/day) drops CoAP `NON` to **`~6.5 mAh/day`** — roughly **8 months usable (10 months nominal)** on a `2,000 mAh` cell before self-discharge and regulator losses.)*

## Link to Day 22 Deep Sleep Capstone Integration Plan

Day 22 combines sleep scheduling and low-overhead telemetry into the capstone edge node design:

1. **Deep-sleep loop design:** Boot → read DHT11/DHT22 (or soil probe) → validate `SensorBundle` v1 → send one packet (`CoAP` for battery-tier clusters; `MQTT` or `HTTPS` for mains-tier `bench-ZEL-RSKR3`) → `esp_deep_sleep_start()` for `55 s` (or `5–15 min` on battery field clusters).
2. **Cut Wi-Fi association cost (largest lever):** Because Wi-Fi connect (`~200 mAs`) dwarfs the protocol send (`~12–20 mAs` CoAP `NON`/`CON`), Day 22 should test **static IP + cached Wi-Fi channel/BSSID** (and RTC-memory state) to trim wake time below `2 s`.
3. **Measure real current before finalizing:** Replace the illustrative estimates above on Day 22 with bench measurements (INA219 or multimeter µA/mA logging) and log wake duration (`millis()`) on Serial.
4. **Hardware & sleep hygiene:** Disable unused peripherals/LEDs, use `RTC_DATA_ATTR` counters to track wake cycles and retry counts across sleep, and gate sensor power with a GPIO/MOSFET when using a bare battery board.
5. **Security on constrained wakeups (Day 18 link):** Pair Day 22 battery CoAP nodes with **CoAPS DTLS PSK/session resumption** (or LAN gateway bridging to MQTTS `8883/TCP`) rather than running full certificate TLS handshakes on every `55 s` wake.
