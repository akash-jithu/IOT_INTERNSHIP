#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <time.h>
#include <math.h>
#include <string.h>
#include "secrets.h"

#define DHTPIN 27
#define DHTTYPE DHT11

const char* TELEMETRY_URL = "https://careers.nexforz.com/api/iot-lab/v1/telemetry";
const char* FW_VERSION    = "0.16.0";
const int   SCHEMA_VERSION = 1;

const unsigned long POST_INTERVAL_MS = 60000;   // 60 s
const int           MAX_RETRIES      = 3;       // Up to 3 retries on transient errors
const unsigned long BACKOFF_BASE_MS  = 1000;    // 1 s -> 2 s -> 4 s

DHT dht(DHTPIN, DHTTYPE);
char payload[512];                              // Fixed buffer avoids loop String fragmentation
unsigned long lastPostMs = 0;

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi...");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(WiFi.status() == WL_CONNECTED ? "\nWiFi connected" : "\nWiFi failed");
}

bool syncNTP() {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  struct tm ti;
  for (int i = 0; i < 10; i++) {
    if (getLocalTime(&ti, 1000) && ti.tm_year + 1900 >= 2024) {
      return true;
    }
  }
  return false;
}

bool getIsoTime(char* out, size_t len) {
  struct tm ti;
  if (getLocalTime(&ti, 200) && ti.tm_year + 1900 >= 2024) {
    strftime(out, len, "%Y-%m-%dT%H:%M:%SZ", &ti);
    return true;
  }
  strncpy(out, "1970-01-01T00:00:00Z", len - 1);
  out[len - 1] = '\0';
  return false;
}

// Returns true to retry (network error, 429, or 5xx); false when done or non-retryable 4xx
bool sendOnce(size_t payloadLen) {
  WiFiClientSecure client;
  client.setInsecure();   // Lab mode; Day 18 replaces this with CA cert verification

  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(10000);

  unsigned long t0 = millis();
  if (!http.begin(client, TELEMETRY_URL)) {
    Serial.println("HTTP ERROR: begin() failed");
    return true;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Iot-Lab-Key", IOT_LAB_API_KEY);

  int code = http.POST(reinterpret_cast<uint8_t*>(payload), payloadLen);
  unsigned long latencyMs = millis() - t0;
  String body = (code > 0) ? http.getString() : "";
  http.end();

  if (code == 202 || code == 200) {
    Serial.printf("HTTP %d Accepted | latency=%lu ms | bytes=%u | free_heap=%u | body=%s\n",
                  code, latencyMs, (unsigned)payloadLen, ESP.getFreeHeap(), body.c_str());
    return false;
  }
  if (code == 401) {
    Serial.printf("HTTP 401 Unauthorized (check X-Iot-Lab-Key) | latency=%lu ms | loop continues\n",
                  latencyMs);
    return false;
  }
  if (code == 422) {
    Serial.printf("HTTP 422 Validation Error | latency=%lu ms | body=%s | loop continues\n",
                  latencyMs, body.c_str());
    return false;
  }
  if (code >= 400 && code < 500 && code != 429) {
    Serial.printf("HTTP %d Client Error | latency=%lu ms | body=%s | loop continues\n",
                  code, latencyMs, body.c_str());
    return false;
  }

  Serial.printf("HTTP %d Transient Error (%s) | latency=%lu ms\n",
                code, code < 0 ? http.errorToString(code).c_str() : "server/rate-limit", latencyMs);
  return true;
}

void postSensorBundle() {
  char ts[25];
  bool timeValid = getIsoTime(ts, sizeof(ts));
  if (!timeValid && WiFi.status() == WL_CONNECTED && syncNTP()) {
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
    return;
  }

  JsonDocument doc;
  doc["schema_version"] = SCHEMA_VERSION;
  doc["node_id"]        = DEVICE_ID;
  doc["ts"]             = ts;
  doc["fw_version"]     = FW_VERSION;
  JsonObject sensors    = doc["sensors"].to<JsonObject>();
  sensors["temp_c"]       = roundf(temp * 10.0f) / 10.0f;
  sensors["humidity_pct"] = roundf(hum * 10.0f) / 10.0f;
  doc["time_valid"]     = timeValid;
  doc["sensor_valid"]   = sensorValid;

  if (doc.overflowed()) {
    Serial.println("SKIPPED: JsonDocument overflow");
    return;
  }

  size_t len = serializeJson(doc, payload, sizeof(payload));
  if (len == 0 || len >= sizeof(payload)) {
    Serial.println("SKIPPED: payload serialization failed");
    return;
  }

  Serial.printf("\nPayload (%u B): %s\n", (unsigned)len, payload);

  for (int attempt = 0; attempt <= MAX_RETRIES; attempt++) {
    if (attempt > 0) {
      unsigned long waitMs = BACKOFF_BASE_MS << (attempt - 1);
      Serial.printf("Retry %d/%d in %lu ms...\n", attempt, MAX_RETRIES, waitMs);
      delay(waitMs);
    }
    if (!sendOnce(len)) {
      return;
    }
  }
  Serial.println("Max retries reached; loop continues next cycle.");
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("\nNexforz Day 16 - HTTPS POST SensorBundle v1");
  dht.begin();
  delay(2000);
  connectWiFi();
  if (WiFi.status() == WL_CONNECTED) {
    syncNTP();
  }
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected; reconnecting...");
    WiFi.reconnect();
    delay(5000);
    return;
  }

  unsigned long now = millis();
  if (lastPostMs == 0 || (now - lastPostMs >= POST_INTERVAL_MS)) {
    lastPostMs = now;
    postSensorBundle();
  }
  delay(20);
}