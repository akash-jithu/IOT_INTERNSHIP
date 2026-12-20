#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include "secrets.h"

// DHT11 configuration (verified on GPIO 27)
#define DHTPIN 27
#define DHTTYPE DHT11

// Nexforz IoT Lab endpoint
const char* url =
    "https://careers.nexforz.com/api/iot-lab/v1/telemetry";

// Sampling interval: 60 seconds
const unsigned long POST_INTERVAL = 60000;
unsigned long lastSend = 0;

// Wi-Fi reconnection timer
unsigned long lastReconnectAttempt = 0;
const unsigned long RECONNECT_INTERVAL = 5000;

DHT dht(DHTPIN, DHTTYPE);

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to WiFi...");

  unsigned long start = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - start < 15000) {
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

void sendTelemetry() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected; telemetry skipped");
    return;
  }

  // Read DHT11
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("ERROR: DHT11 reading failed");
    return;
  }

  // HTTPS client
  WiFiClientSecure client;

  // TEMPORARY DIAGNOSTIC ONLY:
  // Disables TLS certificate verification.
  // Replace with setCACert(trustedRootCA) before normal use.
  client.setInsecure();

  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(10000);

  Serial.println("\nOpening HTTPS connection...");

  if (!http.begin(client, url)) {
    Serial.println("ERROR: HTTPS initialization failed");
    return;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Iot-Lab-Key", IOT_LAB_API_KEY);

  // Build telemetry JSON
  JsonDocument doc;
  doc["device_id"] = DEVICE_ID;
  doc["temperature_c"] = temperature;
  doc["humidity_pct"] = humidity;

  String payload;
  serializeJson(doc, payload);

  Serial.println("Sending telemetry...");
  Serial.println(payload);

  int code = http.POST(payload);

  Serial.print("HTTP response: ");
  Serial.println(code);

  if (code == 200 || code == 202) {
    Serial.println("SUCCESS: Telemetry accepted");
    Serial.println(http.getString());
  } else if (code == 401) {
    Serial.println("ERROR: Invalid or missing API key");
    Serial.println(http.getString());
  } else if (code == 422) {
    Serial.println("ERROR: Invalid telemetry fields");
    Serial.println(http.getString());
  } else if (code < 0) {
    Serial.print("Connection error: ");
    Serial.println(http.errorToString(code));
  } else {
    Serial.println("Server returned an HTTP error");
    Serial.println(http.getString());
  }

  // Always release HTTP resources
  http.end();
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\nNexforz Day 7 - HTTPS Telemetry");

  dht.begin();
  delay(2000);  // Allow DHT11 to stabilize before first reading
  connectWiFi();
}

void loop() {
  // Retry Wi-Fi connection every 5 seconds
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - lastReconnectAttempt >=
        RECONNECT_INTERVAL) {
      lastReconnectAttempt = millis();
      Serial.println("Attempting WiFi reconnection...");
      WiFi.reconnect();
    }

    delay(100);
    return;
  }

  // Send immediately after startup, then every 60 seconds
  if (lastSend == 0 ||
      millis() - lastSend >= POST_INTERVAL) {
    lastSend = millis();
    sendTelemetry();
  }

  delay(100);
}