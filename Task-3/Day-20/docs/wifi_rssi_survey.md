#  Wi-Fi Site Survey & IP Plan

- **SSID Tested:** `Ghost S24 FE` (2.4 GHz lab AP; replace with farm SSID on site)
- **Node Tested:** `bench-ZEL-RSKR3` (`ESP32-WROOM-32`)
- **IP Plan (Lab Subnet):** Broker `10.101.179.66`, Edge Node `10.101.179.229` (assign static DHCP reservations per MAC in production)

## RSSI Measurements by Install Location

| Location ID | Description / Mock Scaffolding Position | Height | Distance & Obstacles | Measured RSSI (dBm) | Status (`>= -75 dBm`) | Notes |
|---|---|---|---|---|---|---|
| **L1** | Lab bench baseline (soak start) | `0.8 m` | `1 m`, clear LOS | `-11` to `-14 dBm` | **Pass (Excellent)** | Observed in `soak_test_5m.log` |
| **L2** | Elevated shelf (mock scaffolding beam) | `2.5 m` | `3 m`, near wall | `-29` to `-41 dBm` *(or replace)* | **Pass (Good)** | Replace if measured separately |
| **L3** | Behind metal frame / doorway | `1.5 m` | `5 m`, partial occlusion | `-44` to `-55 dBm` *(or replace)* | **Pass (Good)** | Worst soak sample was `-55 dBm` |
| **L4** | Far corner of room / polyhouse bay edge | `2.0 m` | `8–10 m`, furthest span | `<FILL_DBM>` | Pass / Fail | Relocate AP if `< -75 dBm` |

## Site Survey Guidelines

- **Thresholds:** `>= -65 dBm` = **Pass (Good)**, `-66 to -75 dBm` = **Pass with Margin (Monitor)**, `< -75 dBm` = **Fail (Add AP / Relocate Node or use external-antenna ESP32-WROOM-32U)**.
- **Mounting:** Keep the ESP32 PCB antenna at least `5–10 cm` clear of galvanized scaffolding pipes and oriented vertically to match AP polarization.
