#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <DHT.h>
#include <time.h>
#include <math.h>
#include <string.h>
#include <ctype.h>
#include "secrets.h"
#include "ca_certs.h"

// Hardware (bench-ZEL-RSKR3)
#define DHTPIN  27
#define DHTTYPE DHT11

// Choose exactly ONE active transport (avoids duplicate uploads)
#define TRANSPORT_HTTPS 1
#define TRANSPORT_MQTTS 2
#define ACTIVE_TRANSPORT TRANSPORT_MQTTS   // Switch to TRANSPORT_MQTTS for 8883 test

const char* TELEMETRY_URL  = "https://careers.nexforz.com/api/iot-lab/v1/telemetry";
const char* FW_VERSION     = "0.18.0";
const int   SCHEMA_VERSION = 1;

const unsigned long POST_INTERVAL_MS = 60000;   // 60 s cadence
const unsigned long MQTT_RETRY_MS    = 5000;
const uint32_t      HTTP_TIMEOUT_MS  = 10000;

DHT dht(DHTPIN, DHTTYPE);

// Dedicated TLS clients validated against pinned root CA bundles
WiFiClientSecure mqttTlsClient;
PubSubClient mqtt(mqttTlsClient);

char payload[512];
char telemetryTopic[96];
char statusTopic[96];
char mqttClientId[32];

unsigned long lastSendMs      = 0;
unsigned long lastMqttRetryMs = 0;
bool          otaEnabled      = false;

bool isValidPemConfigured(const char* pem) {
  return pem != nullptr &&
         strstr(pem, "-----BEGIN CERTIFICATE-----") != nullptr &&
         strstr(pem, "REPLACE_WITH_") == nullptr;
}

bool isValidOtaPassword(const char* pw) {
  return pw != nullptr &&
         strlen(pw) >= 8 &&
         strcmp(pw, "CHANGE_ME_OTA_PASSWORD") != 0;
}

void buildLowercaseId(const char* src, char* dst, size_t dstSize) {
  size_t i = 0;
  for (; src[i] != '\0' && i < dstSize - 1; i++) {
    dst[i] = (char)tolower((unsigned char)src[i]);
  }
  dst[i] = '\0';
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  // WPA2-PSK / WPA3 standard farm AP connection.
  // For WPA2-Enterprise EAP farms, see docs/secrets_hygiene.md for EAP setup.
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to WiFi...");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\nWiFi connected | IP=%s | RSSI=%d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
  } else {
    Serial.println("\nWiFi connect failed (will retry)");
  }
}

bool syncNTP(int maxTries = 12) {
  // Valid UTC time is mandatory before X.509 certificate expiry checks
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  Serial.print("Syncing NTP (required for TLS cert check)...");
  struct tm ti;
  for (int i = 0; i < maxTries; i++) {
    if (getLocalTime(&ti, 1000) && ti.tm_year + 1900 >= 2024) {
      Serial.println(" OK");
      return true;
    }
    Serial.print(".");
  }
  Serial.println(" FAILED");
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

void setupOTA() {
  if (!isValidOtaPassword(OTA_PASSWORD)) {
    otaEnabled = false;
    Serial.println("[OTA] DISABLED: Set a unique OTA_PASSWORD (>= 8 chars) in secrets.h");
    return;
  }

  ArduinoOTA.setHostname(DEVICE_ID);
  ArduinoOTA.setPassword(OTA_PASSWORD);

  ArduinoOTA.onStart([]() {
    Serial.println("[OTA] Update starting (password accepted; image is NOT cryptographically signed)");
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\n[OTA] Update complete; rebooting");
  });
  ArduinoOTA.onError([](ota_error_t err) {
    Serial.printf("[OTA] Error[%u]\n", (unsigned)err);
  });

  ArduinoOTA.begin();
  otaEnabled = true;
  Serial.printf("[OTA] Enabled with password auth | hostname=%s.local\n", DEVICE_ID);
}

size_t buildSensorBundleJson(char* out, size_t outSize) {
  char ts[25];
  bool timeValid = getIsoTime(ts, sizeof(ts));
  if (!timeValid && WiFi.status() == WL_CONNECTED && syncNTP(4)) {
    timeValid = getIsoTime(ts, sizeof(ts));
  }

  float temp = dht.readTemperature();
  float hum  = dht.readHumidity();
  bool sensorValid = !isnan(temp) && !isnan(hum) &&
                     temp >= -40.0f && temp <= 80.0f &&
                     hum >= 0.0f && hum <= 100.0f;

  if (!timeValid || !sensorValid) {
    Serial.printf("SKIPPED: time_valid=%s sensor_valid=%s\n",
                  timeValid ? "true" : "false",
                  sensorValid ? "true" : "false");
    return 0;
  }

  JsonDocument doc;
  doc["schema_version"] = SCHEMA_VERSION;
  doc["node_id"]        = DEVICE_ID;
  doc["ts"]             = ts;
  doc["fw_version"]     = FW_VERSION;

  JsonObject sensors = doc["sensors"].to<JsonObject>();
  sensors["temp_c"]       = roundf(temp * 10.0f) / 10.0f;
  sensors["humidity_pct"] = roundf(hum * 10.0f) / 10.0f;

  doc["time_valid"]   = timeValid;
  doc["sensor_valid"] = sensorValid;

  if (doc.overflowed()) {
    Serial.println("SKIPPED: JsonDocument overflow");
    return 0;
  }

  size_t len = serializeJson(doc, out, outSize);
  if (len == 0 || len >= outSize) {
    Serial.println("SKIPPED: payload serialization failed");
    return 0;
  }
  out[len] = '\0';
  return len;
}

void sendHttpsVerified(size_t payloadLen) {
  if (!isValidPemConfigured(ROOT_CA_PEM)) {
    Serial.println("[HTTPS TLS] BLOCKED: Paste real ROOT_CA_PEM into ca_certs.h (fail-closed)");
    return;
  }

  WiFiClientSecure tlsClient;
  tlsClient.setCACert(ROOT_CA_PEM);   // Strict X.509 certificate verification

  HTTPClient http;
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);

  unsigned long t0 = millis();
  if (!http.begin(tlsClient, TELEMETRY_URL)) {
    Serial.println("[HTTPS TLS] ERROR: http.begin() failed");
    return;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Iot-Lab-Key", IOT_LAB_API_KEY);

  int code = http.POST(reinterpret_cast<uint8_t*>(payload), payloadLen);
  unsigned long latencyMs = millis() - t0;
  String body = (code > 0) ? http.getString() : "";
  http.end();

  if (code == 202 || code == 200) {
    Serial.printf("[HTTPS TLS] HTTP %d Accepted | %lu ms | %u B | free_heap=%u | body=%s\n",
                  code, latencyMs, (unsigned)payloadLen, ESP.getFreeHeap(), body.c_str());
  } else if (code == 401 || code == 422) {
    Serial.printf("[HTTPS TLS] HTTP %d Error | %lu ms | body=%s\n",
                  code, latencyMs, body.c_str());
  } else {
    Serial.printf("[HTTPS TLS] FAILED code=%d (%s) | %lu ms\n",
                  code, code < 0 ? http.errorToString(code).c_str() : "server", latencyMs);
  }
}

bool ensureMqttsConnected() {
  if (mqtt.connected()) {
    return true;
  }
  if (!isValidPemConfigured(MQTT_ROOT_CA_PEM)) {
    Serial.println("[MQTTS] BLOCKED: Paste real broker CA PEM into ca_certs.h (fail-closed)");
    return false;
  }

  unsigned long now = millis();
  if (now - lastMqttRetryMs < MQTT_RETRY_MS) {
    return false;
  }
  lastMqttRetryMs = now;

  const char* user = (MQTT_USER[0] != '\0') ? MQTT_USER : nullptr;
  const char* pass = (MQTT_PASS[0] != '\0') ? MQTT_PASS : nullptr;
  if (user == nullptr || strcmp(MQTT_PASS, "CHANGE_ME_UNIQUE_MQTT_PASSWORD") == 0) {
    Serial.println("[MQTTS] WARNING: Configure unique per-node MQTT_USER/MQTT_PASS in secrets.h");
  }

  Serial.printf("[MQTTS] Connecting tls://%s:%u as %s...",
                MQTT_BROKER_TLS, (unsigned)MQTTS_PORT, mqttClientId);
  bool ok = mqtt.connect(mqttClientId, user, pass, statusTopic, 1, true, "offline");
  if (ok) {
    Serial.println(" CONNECTED");
    mqtt.publish(statusTopic, "online", true);
    return true;
  }

  Serial.printf(" FAILED rc=%d (check CA cert, NTP clock, ACL, or port 8883)\n", mqtt.state());
  return false;
}

void sendMqttsVerified(size_t payloadLen) {
  if (!ensureMqttsConnected()) {
    return;
  }
  unsigned long t0 = millis();
  bool ok = mqtt.publish(telemetryTopic, payload, payloadLen);
  unsigned long latencyMs = millis() - t0;
  Serial.printf("[MQTTS] PUBLISH %s | %lu ms | %u B | topic=%s | free_heap=%u\n",
                ok ? "OK" : "FAILED", latencyMs, (unsigned)payloadLen,
                telemetryTopic, ESP.getFreeHeap());
}

void setup() {
  Serial.begin(115200);
  delay(2500);

  Serial.println("\nNexforz Day 18 - TLS Security & Passworded OTA");
  Serial.printf("Node ID   : %s\n", DEVICE_ID);
  Serial.printf("Transport : %s\n",
                (ACTIVE_TRANSPORT == TRANSPORT_MQTTS) ? "MQTTS (8883 TLS)" : "HTTPS (443 TLS)");

  char lowerId[40];
  buildLowercaseId(DEVICE_ID, lowerId, sizeof(lowerId));
  snprintf(telemetryTopic, sizeof(telemetryTopic), "nexforz/polyhouse/%s/telemetry", lowerId);
  snprintf(statusTopic, sizeof(statusTopic), "nexforz/polyhouse/%s/status", lowerId);

  uint64_t chipMac = ESP.getEfuseMac();
  snprintf(mqttClientId, sizeof(mqttClientId), "polyhouse-%06lx",
           (unsigned long)(chipMac & 0xFFFFFF));

  dht.begin();
  delay(2000);

  connectWiFi();
  if (WiFi.status() == WL_CONNECTED) {
    syncNTP();
    setupOTA();
  }

#if ACTIVE_TRANSPORT == TRANSPORT_MQTTS
  mqttTlsClient.setCACert(MQTT_ROOT_CA_PEM);
  mqtt.setServer(MQTT_BROKER_TLS, MQTTS_PORT);
  mqtt.setBufferSize(512);
#endif
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected; reconnecting...");
    WiFi.reconnect();
    delay(5000);
    return;
  }

  if (otaEnabled) {
    ArduinoOTA.handle();
  }

#if ACTIVE_TRANSPORT == TRANSPORT_MQTTS
  if (ensureMqttsConnected()) {
    mqtt.loop();
  }
#endif

  unsigned long now = millis();
  if (lastSendMs == 0 || (now - lastSendMs >= POST_INTERVAL_MS)) {
    lastSendMs = now;
    size_t len = buildSensorBundleJson(payload, sizeof(payload));
    if (len == 0) {
      return;
    }
    Serial.printf("\nPayload (%u B): %s\n", (unsigned)len, payload);

#if ACTIVE_TRANSPORT == TRANSPORT_HTTPS
    sendHttpsVerified(len);
#else
    sendMqttsVerified(len);
#endif
  }

  delay(20);
}