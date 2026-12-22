#ifndef SECRETS_H
#define SECRETS_H


// Wi-Fi credentials (WPA2-PSK minimum; WPA3 preferred — avoid open guest Wi-Fi)
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"

// Optional WPA2-Enterprise (if a farm AP uses 802.1X EAP instead of PSK)
// #define EAP_IDENTITY "YOUR_EAP_IDENTITY"
// #define EAP_USERNAME "YOUR_EAP_USERNAME"
// #define EAP_PASSWORD "YOUR_EAP_PASSWORD"

// Nexforz IoT Lab identity & HTTPS key (unique per intern)
#define DEVICE_ID       "bench-ZEL-RSKR3"
#define IOT_LAB_API_KEY "nil_YOUR_API_KEY_HERE"
#define DEVICE_TOKEN    "YOUR_DEVICE_TOKEN_PLACEHOLDER"

// MQTTS broker settings (use separate MQTT_USER / MQTT_PASS per node)
// Local lab broker IPv4 observed earlier: 10.101.179.66 — recheck via `ipconfig`
// Future production host placeholder: "careers.nexforz.com"
#define MQTT_BROKER_TLS "10.101.179.66"
#define MQTTS_PORT      8883
#define MQTT_USER       "bench-zel-rskr3"
#define MQTT_PASS       "CHANGE_ME_UNIQUE_MQTT_PASSWORD"

// ArduinoOTA password (OTA stays disabled while set to placeholder or < 8 chars)
#define OTA_PASSWORD    "CHANGE_ME_OTA_PASSWORD"

#endif  // SECRETS_H
