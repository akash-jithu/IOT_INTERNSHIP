# Nexforz Polyhouse MQTT Topic Hierarchy

## Naming Conventions

- **All lowercase:** MQTT topics are case-sensitive (`Node-01` and `node-01` are different topics). All node IDs and topic levels use lowercase kebab-case (e.g., `bench-zel-rskr3`, `polyhouse-01`, `polyhouse-02`).
- **No leading slash:** Never start a topic with `/` (it creates an empty root level).
- **Wildcards are subscribe-only:** Never publish to topics containing `+` (single-level wildcard) or `#` (multi-level wildcard).

## Topic Tree Diagram (3+ Nodes)

```text
nexforz/
└── polyhouse/
    ├── bench-zel-rskr3/               # Bench test ESP32 node
    │   ├── telemetry                  # [Pub: Node | QoS 0] SensorBundle v1 JSON (every 60 s)
    │   ├── status                     # [Pub: Node / Broker LWT | QoS 1 | Retained] "online" / "offline"
    │   └── command/
    │       ├── irrigation             # [Sub: Node | QoS 1] {"cmd":"ON","duration_s":300}
    │       └── config                 # [Sub: Node | QoS 1] {"poll_interval_s":60}
    │
    ├── polyhouse-01/                  # Production polyhouse zone 1
    │   ├── telemetry                  # [Pub: Node | QoS 0] SensorBundle v1 JSON
    │   ├── status                     # [Pub: Node / Broker LWT | QoS 1 | Retained] "online" / "offline"
    │   └── command/
    │       ├── irrigation             # [Sub: Node | QoS 1] Valve / pump control
    │       └── ventilation            # [Sub: Node | QoS 1] Fan / shade control
    │
    └── polyhouse-02/                  # Production polyhouse zone 2
        ├── telemetry                  # [Pub: Node | QoS 0] SensorBundle v1 JSON
        ├── status                     # [Pub: Node / Broker LWT | QoS 1 | Retained] "online" / "offline"
        └── command/
            ├── irrigation             # [Sub: Node | QoS 1] Valve / pump control
            └── ventilation            # [Sub: Node | QoS 1] Fan / shade control
