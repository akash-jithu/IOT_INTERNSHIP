#ifndef SECRETS_H
#define SECRETS_H

// Wi-Fi credentials (2.4 GHz network / hotspot)
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"

// Current Nexforz IoT Lab credentials (Day 7-9 HTTPS)
#define IOT_LAB_API_KEY "nil_YOUR_API_KEY_HERE"
#define DEVICE_ID       "bench-ZEL-RSKR3"

// Planned Nexforz Platform per-device credential (Day 15+ placeholder; API token or JWT)
#define DEVICE_TOKEN    "YOUR_DEVICE_TOKEN_PLACEHOLDER"

// Local Mosquitto Lab Broker (used when NEXFORZ_PLATFORM is undefined)
// Laptop Wi-Fi IPv4 observed on 2026-12-21; recheck with `ipconfig` if hotspot IP changes
#define MQTT_BROKER     "10.101.179.66"
#define MQTT_PORT       1883
#define MQTT_USER       ""
#define MQTT_PASS       ""

#endif
