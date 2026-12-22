#  Polyhouse Alert Thresholds & Agritech Rationale

Target environment: **Oyster / Button Mushroom Polyhouse** (fruiting phase optimal relative humidity: **85–92% RH**, temperature: **20–26 °C**).

## Threshold Bands & UI Indicators

| Metric | Band | Threshold Range | UI Color & Icon | Agritech Rationale | Operator Action |
|---|---|---|---|---|---|
| **Relative Humidity (RH)** | **Critical Low** | `< 80% RH` | Red (`#ef4444`) + `🔻` | Rapid cap desiccation, cracked pileus, stunted pinhead formation, and yield loss. | Inspect misting pump/solenoid, water tank level, or confirm bench-mode sensor test. |
| **Relative Humidity (RH)** | **Warning Low** | `80% – 84.9% RH` | Amber (`#f59e0b`) + `⚠` | Drifting below optimal fruiting moisture; substrate surface begins drying. | Trigger short misting pulse or shorten misting interval. |
| **Relative Humidity (RH)** | **Optimal Target** | `85% – 92% RH` | Green (`#22c55e`) + `✓` | Ideal mushroom fruiting microclimate balancing evaporation and turgor. | No action required. |
| **Relative Humidity (RH)** | **Warning High** | `92.1% – 95% RH` | Amber (`#f59e0b`) + `⚠` | Approaching saturation; reduced transpiration slows nutrient transport. | Increase exhaust fan duty cycle slightly. |
| **Relative Humidity (RH)** | **Critical High** | `> 95% RH` | Red (`#ef4444`) + `💧` | Standing condensation on caps triggers bacterial blotch (*Pseudomonas tolaasii*) and mold; also stresses ESP32 enclosure seals. | Pause misting immediately; run cross-ventilation fans. |
| **Temperature** | **Warning / Critical Low** | `< 18 °C` | Amber / Red + `❄` | Slows mycelium fruiting and extends harvest cycle. | Close side vents / check shade-net airflow. |
| **Temperature** | **Optimal Target** | `20 – 26 °C` | Green (`#22c55e`) + `✓` | Balanced growth rate for tropical oyster mushroom varieties. | No action required. |
| **Temperature** | **Critical High** | `> 28 °C` | Red (`#ef4444`) + `🔥` | Heat stress causes deformed fruiting bodies and encourages green mold (*Trichoderma*). | Activate misting + shade/exhaust cooling. |
| **Connectivity (LWT)** | **Node Offline** | `status == "offline"` (or `last_seen > 3 × interval`) | Slate/Red + `⚡` | Node lost power, Wi-Fi, or crashed; polyhouse bay is now unmonitored. | Follow Day 20 Rollback Runbook (check breaker, AP, or swap spare node). |

## Anti-Flapping Hysteresis & Debounce Rules

To prevent alert fatigue when DHT11/DHT22 readings oscillate ±1–2% around a boundary:

1. **Deadband (Hysteresis = `2.0% RH` / `1.0 °C`):**
   - `CRITICAL LOW RH` triggers at `< 80.0%`, and **clears only when RH rises `>= 82.0%`**.
   - `CRITICAL HIGH RH` triggers at `> 95.0%`, and **clears only when RH drops `<= 93.0%`**.
2. **Consecutive-Sample Debounce:** Require **2 consecutive valid readings** (e.g., `60 s` at `30 s` cadence) outside the threshold before raising an alert banner or notification.
3. **Operator Acknowledgement:** Clicking **Acknowledge** dims the alert card and suppresses repeat notifications for that incident until the condition clears and re-triggers (or escalates after `30 min` unresolved).
