#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "secrets.h"

// Nexforz IoT Lab Read Endpoints
const char* LATEST_URL =
    "https://careers.nexforz.com/api/iot-lab/v1/telemetry/latest";
const char* SERIES_URL =
    "https://careers.nexforz.com/api/iot-lab/v1/telemetry/series?field=temperature_c&limit=24";

// Polling & Irrigation Configuration
const unsigned long POLL_INTERVAL = 30000;       // 30 seconds (within 30-60 s target)
const unsigned long RECONNECT_INTERVAL = 5000;   // 5 seconds
const float IRRIGATION_HUMIDITY_THRESHOLD = 60.0f;

unsigned long lastPoll = 0;
unsigned long lastReconnectAttempt = 0;

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to WiFi...");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWiFi connection failed");
  }
}

// Reusable HTTPS GET helper returning HTTP status code, body, and round-trip latency
int httpGetJson(const char* url, String& responseBody, unsigned long& latencyMs) {
  WiFiClientSecure client;
  client.setInsecure();  // Temporary TLS setting until CA pinning

  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(10000);

  if (!http.begin(client, url)) {
    Serial.println("ERROR: HTTPS initialization failed");
    return -100;
  }

  http.addHeader("Accept", "application/json");
  http.addHeader("X-Iot-Lab-Key", IOT_LAB_API_KEY);

  unsigned long tStart = millis();
  int code = http.GET();
  latencyMs = millis() - tStart;

  if (code > 0) {
    responseBody = http.getString();
  } else {
    responseBody = "";
    Serial.print("Connection error: ");
    Serial.println(http.errorToString(code));
  }

  http.end();
  return code;
}

void fetchLatestAndEvaluateIrrigation() {
  Serial.println("\n================ GET /telemetry/latest ================");
  String body;
  unsigned long latencyMs = 0;
  int code = httpGetJson(LATEST_URL, body, latencyMs);

  Serial.print("HTTP status: ");
  Serial.print(code);
  Serial.print(" | Latency: ");
  Serial.print(latencyMs);
  Serial.println(" ms");

  if (code == 401 || code == 403) {
    Serial.println("ERROR: Invalid, inactive, or missing API key");
    Serial.println(body);
    return;
  }
  if (code != 200) {
    Serial.println("ERROR: Unexpected response from /telemetry/latest");
    Serial.println(body);
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body);
  if (err) {
    Serial.print("ERROR: JSON parse failed: ");
    Serial.println(err.c_str());
    Serial.println(body);
    return;
  }

  JsonObject latest = doc["latest"].as<JsonObject>();
  if (latest.isNull() || latest["temperature_c"].isNull() || latest["humidity_pct"].isNull()) {
    Serial.println("WARN: 'latest' fields missing (POST telemetry first or inspect raw JSON):");
    Serial.println(body);
    return;
  }

  float tempC = latest["temperature_c"].as<float>();
  float humidityPct = latest["humidity_pct"].as<float>();
  const char* lastSeen = doc["last_seen_at"] | latest["last_seen_at"] | "N/A";
  const char* lastProto = doc["last_protocol"] | latest["last_protocol"] | "N/A";

  Serial.print("Latest Temp      : ");
  Serial.print(tempC, 1);
  Serial.println(" C");
  Serial.print("Latest Humidity  : ");
  Serial.print(humidityPct, 1);
  Serial.println(" %");
  Serial.print("Last Seen At     : ");
  Serial.println(lastSeen);
  Serial.print("Last Protocol    : ");
  Serial.println(lastProto);

  // Simple humidity-driven irrigation control decision
  if (humidityPct < IRRIGATION_HUMIDITY_THRESHOLD) {
    Serial.print("IRRIGATION STATE : ON (humidity < ");
    Serial.print(IRRIGATION_HUMIDITY_THRESHOLD, 1);
    Serial.println(" %)");
  } else {
    Serial.print("IRRIGATION STATE : OFF (humidity >= ");
    Serial.print(IRRIGATION_HUMIDITY_THRESHOLD, 1);
    Serial.println(" %)");
  }
}

void fetchTemperatureSeries() {
  Serial.println("\n================ GET /telemetry/series ================");
  String body;
  unsigned long latencyMs = 0;
  int code = httpGetJson(SERIES_URL, body, latencyMs);

  Serial.print("HTTP status: ");
  Serial.print(code);
  Serial.print(" | Latency: ");
  Serial.print(latencyMs);
  Serial.println(" ms");

  if (code != 200) {
    Serial.println("ERROR: Unexpected response from /telemetry/series");
    Serial.println(body);
    return;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body);
  if (err) {
    Serial.print("ERROR: JSON parse failed: ");
    Serial.println(err.c_str());
    Serial.println(body);
    return;
  }

  JsonArray labels = doc["labels"].as<JsonArray>();
  JsonArray values = doc["values"].as<JsonArray>();

  if (labels.isNull() || values.isNull()) {
    Serial.println("INFO: Expected 'labels'/'values' arrays not found at root. Raw JSON:");
    Serial.println(body);
    return;
  }

  size_t count = min(labels.size(), values.size());
  Serial.print("Series field: temperature_c | Points returned: ");
  Serial.println(count);

  for (size_t i = 0; i < count; i++) {
    Serial.print("  [");
    Serial.print(i + 1);
    Serial.print("] ");
    Serial.print(labels[i].as<const char*>());
    Serial.print(" -> ");
    if (values[i].isNull()) {
      Serial.println("null");
    } else {
      Serial.print(values[i].as<float>(), 1);
      Serial.println(" C");
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nNexforz Day 9 - Read Telemetry (Latest & Series)");
  connectWiFi();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - lastReconnectAttempt >= RECONNECT_INTERVAL) {
      lastReconnectAttempt = millis();
      Serial.println("Attempting WiFi reconnection...");
      WiFi.reconnect();
    }
    delay(100);
    return;
  }

  if (lastPoll == 0 || millis() - lastPoll >= POLL_INTERVAL) {
    lastPoll = millis();
    fetchLatestAndEvaluateIrrigation();
    fetchTemperatureSeries();
  }

  delay(100);
}