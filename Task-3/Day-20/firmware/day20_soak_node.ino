#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <time.h>
#include <math.h>
#include <string.h>
#include <ctype.h>
#include "config_manager.h"
#include "ca_certs.h"

#define DHTPIN  27
#define DHTTYPE DHT11

const char*         FW_VERSION    = "0.20.0";
const unsigned long WIFI_RETRY_MS = 10000;
const unsigned long MQTT_RETRY_MS = 5000;

DHT              dht(DHTPIN, DHTTYPE);
NodeConfig       cfg;
WiFiClient       plainClient;
WiFiClientSecure tlsClient;
PubSubClient     mqtt;

char mqttClientId[32];
char telemetryTopic[96];
char diagTopic[96];
char statusTopic[96];
char payloadBuf[512];

bool          wasWifiConnected = false;
bool          firstPubSent     = false;
unsigned long lastPubMs        = 0;
unsigned long lastWifiRetryMs  = 0;
unsigned long lastMqttRetryMs  = 0;

// Soak-test counters
uint32_t wifiReconnectCount = 0;
uint32_t mqttReconnectCount = 0;
uint32_t dhtTotalReads      = 0;
uint32_t dhtFailedReads     = 0;

void buildLowercaseId(const char* src, char* dst, size_t dstSize) {
  size_t i = 0;
  for (; src[i] != '\0' && i < dstSize - 1; i++) {
    dst[i] = (char)tolower((unsigned char)src[i]);
  }
  dst[i] = '\0';
}

bool syncNTP(int maxTries = 10) {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  struct tm ti;
  for (int i = 0; i < maxTries; i++) {
    if (getLocalTime(&ti, 1000) && ti.tm_year + 1900 >= 2024) {
      return true;
    }
  }
  return false;
}

bool getIsoTime(char* out, size_t outSize) {
  struct tm ti;
  if (getLocalTime(&ti, 200) && ti.tm_year + 1900 >= 2024) {
    strftime(out, outSize, "%Y-%m-%dT%H:%M:%SZ", &ti);
    return true;
  }
  strncpy(out, "1970-01-01T00:00:00Z", outSize - 1);
  out[outSize - 1] = '\0';
  return false;
}

bool connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(cfg.wifiSsid, cfg.wifiPass);
  Serial.printf("Connecting WiFi '%s'...", cfg.wifiSsid);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(300);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    wasWifiConnected = true;
    Serial.printf("\nWiFi OK | IP=%s | RSSI=%d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    return true;
  }
  Serial.println("\nWiFi FAILED");
  return false;
}

bool ensureMqttConnected() {
  if (mqtt.connected()) return true;
  unsigned long now = millis();
  if (now - lastMqttRetryMs < MQTT_RETRY_MS) return false;
  lastMqttRetryMs = now;

  const char* user = cfg.mqttUser[0] ? cfg.mqttUser : nullptr;
  const char* pass = (user && cfg.mqttPass[0]) ? cfg.mqttPass : nullptr;

  Serial.printf("[MQTT] Connecting %s:%u...", cfg.mqttHost, (unsigned)cfg.mqttPort);
  // LWT: QoS 1, retained "offline" on statusTopic
  if (mqtt.connect(mqttClientId, user, pass, statusTopic, 1, true, "offline")) {
    mqttReconnectCount++;
    Serial.println(" CONNECTED (LWT armed)");
    mqtt.publish(statusTopic, "online", true);
    return true;
  }
  Serial.printf(" FAILED rc=%d\n", mqtt.state());
  return false;
}

void publishSoakCycle() {
  char ts[25];
  bool timeValid = getIsoTime(ts, sizeof(ts));
  if (!timeValid && syncNTP(3)) {
    timeValid = getIsoTime(ts, sizeof(ts));
  }

  dhtTotalReads++;
  float temp = dht.readTemperature();
  float hum  = dht.readHumidity();
  bool sensorValid = !isnan(temp) && !isnan(hum);
  if (sensorValid) {
    temp += cfg.tempOffsetC;
    hum  += cfg.humOffsetPct;
    if (temp < -40.0f || temp > 80.0f || hum < 0.0f || hum > 100.0f) {
      sensorValid = false;
    }
  }
  if (!sensorValid) {
    dhtFailedReads++;
  }

  // 1. Standard SensorBundle v1 telemetry (only when valid)
  if (timeValid && sensorValid) {
    JsonDocument doc;
    doc["schema_version"] = 1;
    doc["node_id"]        = cfg.nodeId;
    doc["ts"]             = ts;
    doc["fw_version"]     = FW_VERSION;
    JsonObject sensors    = doc["sensors"].to<JsonObject>();
    sensors["temp_c"]       = roundf(temp * 10.0f) / 10.0f;
    sensors["humidity_pct"] = roundf(hum * 10.0f) / 10.0f;
    doc["time_valid"]     = true;
    doc["sensor_valid"]   = true;

    size_t len = serializeJson(doc, payloadBuf, sizeof(payloadBuf));
    if (len > 0 && len < sizeof(payloadBuf)) {
      mqtt.publish(telemetryTopic, payloadBuf, len);
      Serial.printf("[TEL] %s\n", payloadBuf);
    }
  }

  // 2. Soak diagnostics (always published so failed DHT reads are counted)
  float failPct = (dhtTotalReads > 0) ? (100.0f * dhtFailedReads / dhtTotalReads) : 0.0f;
  JsonDocument diag;
  diag["ts"]              = ts;
  diag["node_id"]         = cfg.nodeId;
  diag["fw_version"]      = FW_VERSION;
  diag["uptime_s"]        = millis() / 1000UL;
  diag["rssi_dbm"]        = WiFi.RSSI();
  diag["free_heap"]       = ESP.getFreeHeap();
  diag["min_free_heap"]   = ESP.getMinFreeHeap();
  diag["wifi_reconnects"] = wifiReconnectCount;
  diag["mqtt_connects"]   = mqttReconnectCount;
  diag["dht_total"]       = dhtTotalReads;
  diag["dht_failed"]      = dhtFailedReads;
  diag["dht_fail_pct"]    = roundf(failPct * 10.0f) / 10.0f;

  size_t dlen = serializeJson(diag, payloadBuf, sizeof(payloadBuf));
  if (dlen > 0 && dlen < sizeof(payloadBuf)) {
    mqtt.publish(diagTopic, payloadBuf, dlen);
    Serial.printf("[SOAK] %s\n", payloadBuf);
  }
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  dht.begin();
  delay(1500);

  Serial.println("\nNexforz Day 20 - Field Deployment & Soak Test Node");
  if (!loadConfig(cfg)) {
    Serial.println("[ERR] NVS 'polyhouse' empty — provision with Day 19 sketch first.");
    while (true) delay(1000);
  }

  char lowerId[40];
  buildLowercaseId(cfg.nodeId, lowerId, sizeof(lowerId));
  snprintf(telemetryTopic, sizeof(telemetryTopic), "nexforz/polyhouse/%s/telemetry", lowerId);
  snprintf(diagTopic,      sizeof(diagTopic),      "nexforz/polyhouse/%s/diag", lowerId);
  snprintf(statusTopic,    sizeof(statusTopic),    "nexforz/polyhouse/%s/status", lowerId);

  uint64_t mac = ESP.getEfuseMac();
  snprintf(mqttClientId, sizeof(mqttClientId), "polyhouse-%06lx", (unsigned long)(mac & 0xFFFFFF));

  dumpConfig(cfg);
  if (connectWiFi()) {
    syncNTP();
  }

  if (cfg.mqttTls) {
    tlsClient.setCACert(MQTT_ROOT_CA_PEM);
    mqtt.setClient(tlsClient);
  } else {
    mqtt.setClient(plainClient);
  }
  mqtt.setServer(cfg.mqttHost, cfg.mqttPort);
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(15);   // LWT fires ~22-25 s after ungraceful power loss
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    unsigned long now = millis();
    if (now - lastWifiRetryMs >= WIFI_RETRY_MS) {
      lastWifiRetryMs = now;
      if (wasWifiConnected) {
        wifiReconnectCount++;
      }
      Serial.printf("[WIFI] Reconnecting (count=%lu)...\n", (unsigned long)wifiReconnectCount);
      WiFi.reconnect();
    }
    delay(20);
    return;
  }

  if (ensureMqttConnected()) {
    mqtt.loop();
    unsigned long now = millis();
    if (!firstPubSent || (now - lastPubMs >= (unsigned long)cfg.sampleIntervalSec * 1000UL)) {
      firstPubSent = true;
      lastPubMs = now;
      publishSoakCycle();
    }
  }
  delay(20);
}