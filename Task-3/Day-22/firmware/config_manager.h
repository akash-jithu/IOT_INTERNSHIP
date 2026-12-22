#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include <Arduino.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <string.h>

// Uncomment ONLY for local bench debugging (never leave enabled in production builds)
// #define DEBUG

#define CONFIG_NAMESPACE      "polyhouse"
#define CONFIG_SCHEMA_VERSION 2

#define DEFAULT_MQTT_HOST     "10.101.179.66"
#define DEFAULT_MQTT_PORT     1883
#define DEFAULT_NODE_ID       "bench-ZEL-RSKR3"
#define DEFAULT_INTERVAL_SEC  60

#define MIN_INTERVAL_SEC      30
#define MAX_INTERVAL_SEC      3600

struct NodeConfig {
  uint32_t configVersion;
  char     wifiSsid[33];
  char     wifiPass[65];
  char     mqttHost[65];
  uint16_t mqttPort;
  bool     mqttTls;
  char     mqttUser[33];
  char     mqttPass[65];
  char     nodeId[40];
  uint32_t sampleIntervalSec;
  float    tempOffsetC;
  float    humOffsetPct;
  float    co2OffsetPpm;      // Added in schema v2
};

inline void copyStr(char* dst, size_t dstSize, const char* src) {
  if (dstSize == 0) {
    return;
  }
  if (src == nullptr) {
    dst[0] = '\0';
    return;
  }
  strncpy(dst, src, dstSize - 1);
  dst[dstSize - 1] = '\0';
}

inline void setConfigDefaults(NodeConfig& c) {
  c.configVersion     = CONFIG_SCHEMA_VERSION;
  c.wifiSsid[0]       = '\0';
  c.wifiPass[0]       = '\0';
  copyStr(c.mqttHost, sizeof(c.mqttHost), DEFAULT_MQTT_HOST);
  c.mqttPort          = DEFAULT_MQTT_PORT;
  c.mqttTls           = false;
  c.mqttUser[0]       = '\0';
  c.mqttPass[0]       = '\0';
  copyStr(c.nodeId, sizeof(c.nodeId), DEFAULT_NODE_ID);
  c.sampleIntervalSec = DEFAULT_INTERVAL_SEC;
  c.tempOffsetC       = 0.0f;
  c.humOffsetPct      = 0.0f;
  c.co2OffsetPpm      = 0.0f;
}

inline bool saveConfig(const NodeConfig& c) {
  Preferences prefs;
  if (!prefs.begin(CONFIG_NAMESPACE, false)) {
    Serial.println("[CFG] ERROR: Failed to open NVS namespace for write");
    return false;
  }

  // Every NVS key stays <= 15 characters (ESP32 NVS limit)
  prefs.putUInt("config_version", c.configVersion);
  prefs.putString("wifi_ssid",    c.wifiSsid);
  prefs.putString("wifi_pass",    c.wifiPass);
  prefs.putString("mqtt_host",    c.mqttHost);
  prefs.putUShort("mqtt_port",    c.mqttPort);
  prefs.putBool("mqtt_tls",       c.mqttTls);
  prefs.putString("mqtt_user",    c.mqttUser);
  prefs.putString("mqtt_pass",    c.mqttPass);
  prefs.putString("node_id",      c.nodeId);
  prefs.putUInt("interval_s",     c.sampleIntervalSec);
  prefs.putFloat("temp_offset",   c.tempOffsetC);
  prefs.putFloat("hum_offset",    c.humOffsetPct);
  prefs.putFloat("co2_offset",    c.co2OffsetPpm);

  prefs.end();
  Serial.printf("[CFG] Saved to NVS '%s' (config_version=%lu, interval_s=%lu)\n",
                CONFIG_NAMESPACE,
                (unsigned long)c.configVersion,
                (unsigned long)c.sampleIntervalSec);
  return true;
}

inline bool saveSampleInterval(uint32_t seconds) {
  if (seconds < MIN_INTERVAL_SEC || seconds > MAX_INTERVAL_SEC) {
    return false;
  }
  Preferences prefs;
  if (!prefs.begin(CONFIG_NAMESPACE, false)) {
    Serial.println("[CFG] ERROR: Failed to open NVS to persist interval_s");
    return false;
  }
  prefs.putUInt("interval_s", seconds);
  prefs.end();
  return true;
}

// Returns true when valid provisioned config exists; false triggers AP provisioning
inline bool loadConfig(NodeConfig& c) {
  setConfigDefaults(c);

  Preferences prefs;
  if (!prefs.begin(CONFIG_NAMESPACE, false)) {
    Serial.println("[CFG] ERROR: Preferences.begin failed");
    return false;
  }

  uint32_t storedVer = prefs.getUInt("config_version", 0);
  if (storedVer == 0) {
    prefs.end();
    Serial.println("[CFG] NVS empty — entering provisioning fallback");
    return false;
  }

  copyStr(c.wifiSsid, sizeof(c.wifiSsid), prefs.getString("wifi_ssid", "").c_str());
  copyStr(c.wifiPass, sizeof(c.wifiPass), prefs.getString("wifi_pass", "").c_str());
  copyStr(c.mqttHost, sizeof(c.mqttHost), prefs.getString("mqtt_host", DEFAULT_MQTT_HOST).c_str());
  c.mqttPort          = prefs.getUShort("mqtt_port", DEFAULT_MQTT_PORT);
  c.mqttTls           = prefs.getBool("mqtt_tls", false);
  copyStr(c.mqttUser, sizeof(c.mqttUser), prefs.getString("mqtt_user", "").c_str());
  copyStr(c.mqttPass, sizeof(c.mqttPass), prefs.getString("mqtt_pass", "").c_str());
  copyStr(c.nodeId,   sizeof(c.nodeId),   prefs.getString("node_id", DEFAULT_NODE_ID).c_str());
  c.sampleIntervalSec = prefs.getUInt("interval_s", DEFAULT_INTERVAL_SEC);
  c.tempOffsetC       = prefs.getFloat("temp_offset", 0.0f);
  c.humOffsetPct      = prefs.getFloat("hum_offset", 0.0f);

  if (c.sampleIntervalSec < MIN_INTERVAL_SEC || c.sampleIntervalSec > MAX_INTERVAL_SEC) {
    c.sampleIntervalSec = DEFAULT_INTERVAL_SEC;
    prefs.putUInt("interval_s", c.sampleIntervalSec);
  }

  // Schema migration: v1 -> v2 adds co2_offset without wiping existing node settings
  if (storedVer < 2) {
    c.co2OffsetPpm  = 0.0f;
    c.configVersion = CONFIG_SCHEMA_VERSION;
    prefs.putFloat("co2_offset", c.co2OffsetPpm);
    prefs.putUInt("config_version", c.configVersion);
    Serial.printf("[CFG] Migrated NVS schema v%lu -> v%d (added co2_offset=0.0)\n",
                  (unsigned long)storedVer, CONFIG_SCHEMA_VERSION);
  } else {
    c.co2OffsetPpm  = prefs.getFloat("co2_offset", 0.0f);
    c.configVersion = storedVer;
  }

  prefs.end();

  if (c.wifiSsid[0] == '\0') {
    Serial.println("[CFG] wifi_ssid missing — entering provisioning fallback");
    return false;
  }
  return true;
}

inline void factoryResetNvs() {
  Preferences prefs;
  if (prefs.begin(CONFIG_NAMESPACE, false)) {
    prefs.clear();
    prefs.end();
    Serial.println("[CFG] NVS namespace 'polyhouse' cleared");
  } else {
    Serial.println("[CFG] ERROR: Failed to open NVS for clear()");
  }
}

inline void dumpConfig(const NodeConfig& c) {
  Serial.println("\n---- NVS CONFIG (namespace: polyhouse) ----");
  Serial.printf("  config_version    : %lu\n", (unsigned long)c.configVersion);
  Serial.printf("  node_id           : %s\n", c.nodeId);
  Serial.printf("  wifi_ssid         : %s\n", c.wifiSsid[0] ? c.wifiSsid : "<empty>");
#ifdef DEBUG
  Serial.printf("  wifi_pass         : %s (DEBUG BUILD)\n", c.wifiPass);
#else
  Serial.printf("  wifi_pass         : <redacted, len=%u>\n", (unsigned)strlen(c.wifiPass));
#endif
  Serial.printf("  mqtt_host         : %s\n", c.mqttHost);
  Serial.printf("  mqtt_port         : %u\n", (unsigned)c.mqttPort);
  Serial.printf("  mqtt_tls          : %s\n", c.mqttTls ? "true" : "false");
  Serial.printf("  mqtt_user         : %s\n", c.mqttUser[0] ? c.mqttUser : "<none>");
#ifdef DEBUG
  Serial.printf("  mqtt_pass         : %s (DEBUG BUILD)\n", c.mqttPass);
#else
  Serial.printf("  mqtt_pass         : <redacted, len=%u>\n", (unsigned)strlen(c.mqttPass));
#endif
  Serial.printf("  sample_interval_s : %lu\n", (unsigned long)c.sampleIntervalSec);
  Serial.printf("  temp_offset_c     : %.2f\n", c.tempOffsetC);
  Serial.printf("  hum_offset_pct    : %.2f\n", c.humOffsetPct);
  Serial.printf("  co2_offset_ppm    : %.1f\n", c.co2OffsetPpm);

  // Non-secret JSON backup line (safe to store before fleet OTA)
  JsonDocument doc;
  doc["config_version"]    = c.configVersion;
  doc["node_id"]           = c.nodeId;
  doc["wifi_ssid"]         = c.wifiSsid;
  doc["mqtt_host"]         = c.mqttHost;
  doc["mqtt_port"]         = c.mqttPort;
  doc["mqtt_tls"]          = c.mqttTls;
  doc["mqtt_user"]         = c.mqttUser;
  doc["sample_interval_s"] = c.sampleIntervalSec;
  doc["temp_offset_c"]     = c.tempOffsetC;
  doc["hum_offset_pct"]    = c.humOffsetPct;
  doc["co2_offset_ppm"]    = c.co2OffsetPpm;

  char out[384];
  size_t n = serializeJson(doc, out, sizeof(out));
  if (n > 0 && n < sizeof(out)) {
    Serial.printf("  export_json       : %s\n", out);
  }
  Serial.println("-------------------------------------------");
}

// Partial or full JSON import over USB serial (preserves omitted secret fields)
inline bool importConfigJson(NodeConfig& c, const char* json, const char*& errMsg) {
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, json);
  if (err) {
    errMsg = err.c_str();
    return false;
  }

  uint32_t incomingVer = doc["config_version"].is<uint32_t>()
                             ? doc["config_version"].as<uint32_t>()
                             : CONFIG_SCHEMA_VERSION;

  if (doc["wifi_ssid"].is<const char*>()) {
    const char* s = doc["wifi_ssid"].as<const char*>();
    if (s[0] != '\0') copyStr(c.wifiSsid, sizeof(c.wifiSsid), s);
  }
  if (doc["wifi_pass"].is<const char*>()) {
    const char* s = doc["wifi_pass"].as<const char*>();
    if (s[0] != '\0') copyStr(c.wifiPass, sizeof(c.wifiPass), s);
  }
  if (doc["mqtt_host"].is<const char*>()) {
    const char* s = doc["mqtt_host"].as<const char*>();
    if (s[0] != '\0') copyStr(c.mqttHost, sizeof(c.mqttHost), s);
  }
  if (doc["mqtt_port"].is<int>()) {
    int p = doc["mqtt_port"].as<int>();
    if (p >= 1 && p <= 65535) c.mqttPort = (uint16_t)p;
  }
  if (doc["mqtt_tls"].is<bool>()) {
    c.mqttTls = doc["mqtt_tls"].as<bool>();
  }
  if (doc["mqtt_user"].is<const char*>()) {
    copyStr(c.mqttUser, sizeof(c.mqttUser), doc["mqtt_user"].as<const char*>());
  }
  if (doc["mqtt_pass"].is<const char*>()) {
    const char* s = doc["mqtt_pass"].as<const char*>();
    if (s[0] != '\0') copyStr(c.mqttPass, sizeof(c.mqttPass), s);
  }
  if (doc["node_id"].is<const char*>()) {
    const char* s = doc["node_id"].as<const char*>();
    if (s[0] != '\0') copyStr(c.nodeId, sizeof(c.nodeId), s);
  }
  if (doc["sample_interval_s"].is<uint32_t>()) {
    uint32_t iv = doc["sample_interval_s"].as<uint32_t>();
    if (iv >= MIN_INTERVAL_SEC && iv <= MAX_INTERVAL_SEC) {
      c.sampleIntervalSec = iv;
    } else {
      errMsg = "sample_interval_s out of range (30..3600)";
      return false;
    }
  }
  if (doc["temp_offset_c"].is<float>() || doc["temp_offset_c"].is<int>()) {
    float v = doc["temp_offset_c"].as<float>();
    if (v >= -20.0f && v <= 20.0f) c.tempOffsetC = v;
  }
  if (doc["hum_offset_pct"].is<float>() || doc["hum_offset_pct"].is<int>()) {
    float v = doc["hum_offset_pct"].as<float>();
    if (v >= -50.0f && v <= 50.0f) c.humOffsetPct = v;
  }
  if (doc["co2_offset_ppm"].is<float>() || doc["co2_offset_ppm"].is<int>()) {
    float v = doc["co2_offset_ppm"].as<float>();
    if (v >= -500.0f && v <= 500.0f) c.co2OffsetPpm = v;
  }

  if (c.wifiSsid[0] == '\0') {
    errMsg = "wifi_ssid cannot be empty";
    return false;
  }

  if (incomingVer < 2) {
    c.co2OffsetPpm = 0.0f;
    Serial.printf("[CFG] Imported v%lu JSON and migrated -> v%d (co2_offset_ppm=0.0)\n",
                  (unsigned long)incomingVer, CONFIG_SCHEMA_VERSION);
  }
  c.configVersion = CONFIG_SCHEMA_VERSION;
  return saveConfig(c);
}

#endif  // CONFIG_MANAGER_H