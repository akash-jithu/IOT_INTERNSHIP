# Task 3 — Day 21: Telemetry Dashboard Wireframe

Interactive HTML/CSS/JS dashboard wireframe (`wireframe/dashboard_wireframe.html`) designed for Nexforz polyhouse stakeholders and farm managers, mapping real firmware topics (`bench-ZEL-RSKR3`, FW `0.20.0`) and Nexforz IoT Lab HTTP endpoints across Desktop and 375 px Mobile layouts.

## Deliverables

- **Wireframe (`wireframe/`):** `dashboard_wireframe.html` — self-contained interactive mock with sortable Fleet List, Node Detail view, 24 h RH/Temp SVG charts, LWT `offline` state (`bay2-south-02`), Alerts Panel with Acknowledge, Day 13 MQTT command controls, Day 19 NVS export preview, and a **375 px Mobile** viewport toggle
- **Documentation (`docs/`):**
  - `data_bindings.md` — Widget-to-MQTT/HTTP binding table, live vs. polled refresh strategy, and placeholder API notes
  - `alert_thresholds.md` — Mushroom polyhouse RH (`85–92%`) and Temp (`20–26 °C`) bands, agritech rationale, and ±2% hysteresis rules
- **Screenshots (`images/`):**
  - `wireframe_desktop_fleet.png` — Desktop Fleet + `bench-ZEL-RSKR3` detail & 24 h charts
  - `wireframe_lwt_offline.png` — LWT `offline` banner & chart gap on `bay2-south-02`
  - `wireframe_mobile_375px.png` — 375 px mobile layout for farm managers

## Checklist Status

- [x] Wireframe covers fleet list + node detail + 24 h charts (`wireframe/dashboard_wireframe.html`)
- [x] Alert thresholds documented with agritech rationale & hysteresis (`docs/alert_thresholds.md`)
- [x] LWT offline state shown in mock UI (`bay2-south-02`)
- [x] Data binding table maps widget -> MQTT topic or HTTP endpoint (`docs/data_bindings.md`)
- [x] Mobile layout sketched at 375 px width (built-in toggle in `dashboard_wireframe.html`)
- [ ] Desktop, LWT offline, and 375 px mobile screenshots saved in `images/`
