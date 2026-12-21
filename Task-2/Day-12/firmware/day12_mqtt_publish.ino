#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <time.h>
#include <math.h>
#include "secrets.h"

// Hardware configuration (same as Day 7-8)
#define DHTPIN 27
#define DHTTYPE DHT11

// Firmware & SensorBundle v1 constants
const int SCHEMA_VERSION = 1;
const char* FW_VERSION = "0.12.0";
const size_t MAX_PAYLOAD_BYTES = 512;

// NTP configuration (UTC)
const char* NTP_SERVER_1 = "pool.ntp.org";
const char* NTP_SERVER_2 = "time.nist.gov";

// Intervals (non-blocking millis timers)
const unsigned long PUBLISH_INTERVAL_MS = 60000;   // >= 60 s telemetry interval
const unsigned long WIFI_RETRY_INTERVAL_MS = 5000;
const unsigned long MQTT_BACKOFF_MIN_MS = 1000;    // 1 s -> 2 -> 4 -> 8 -> 16 -> 30 s
const unsigned long MQTT_BACKOFF_MAX_MS = 30000;

DHT dht(DHTPIN, DHTTYPE);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

// Derived at boot from ESP32 MAC and DEVICE_ID
char mqttClientId[32];
String telemetryTopic;
String statusTopic;

// State trackers
unsigned long lastPublishMs = 0;
unsigned long lastWifiRetryMs = 0;
unsigned long lastMqttAttemptMs = 0;
unsigned long currentBackoffMs = MQTT_BACKOFF_MIN_MS;
bool mqttAttemptedOnce = false;

struct SensorBundle {
  int schemaVersion;
  String nodeId;
  String timestamp;
  String fwVersion;
  float tempC;
  float humidityPct;
  bool timeValid;
  bool sensorValid;
};

// Map PubSubClient state codes to readable diagnostics
const char* mqttStateText(int rc) {
  switch (rc) {
    case -4: return "CONNECTION_TIMEOUT (no CONNACK/ping response)";
    case -3: return "CONNECTION_LOST";
    case -2: return "CONNECT_FAILED (check broker IP, port 1883, firewall)";
    case -1: return "DISCONNECTED";
    case  0: return "CONNECTED";
    case  1: return "BAD_PROTOCOL";
    case  2: return "BAD_CLIENT_ID";
    case  3: return "UNAVAILABLE";
    case  4: return "BAD_CREDENTIALS";
    case  5: return "UNAUTHORIZED";
    default: return "UNKNOWN";
  }
}

// Build unique client ID ("polyhouse-" + last 3 MAC bytes) and lowercase topics
void buildClientIdAndTopics() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(mqttClientId, sizeof(mqttClientId), "polyhouse-%02x%02x%02x",
           mac[3], mac[4], mac[5]);

  String nodeLower = String(DEVICE_ID);
  nodeLower.toLowerCase();

  telemetryTopic = "nexforz/polyhouse/" + nodeLower + "/telemetry";
  statusTopic = "nexforz/polyhouse/" + nodeLower + "/status";

  Serial.print("MQTT Client ID  : ");
  Serial.println(mqttClientId);
  Serial.print("Telemetry Topic : ");
  Serial.println(telemetryTopic);
  Serial.print("Status Topic    : ");
  Serial.println(statusTopic);
}

// Validate SensorBundle v1 before serialization and publish
bool validateBundle(const SensorBundle& b, String& reason) {
  if (b.schemaVersion != SCHEMA_VERSION) {
    reason = "Unsupported schema_version";
    return false;
  }
  if (b.nodeId.length() == 0) {
    reason = "Missing node_id";
    return false;
  }
  if (b.timestamp.length() == 0) {
    reason = "Missing ts";
    return false;
  }
  if (b.timeValid && b.timestamp.startsWith("1970-01-01")) {
    reason = "Placeholder timestamp marked as time_valid=true";
    return false;
  }
  if (b.fwVersion.length() == 0) {
    reason = "Missing fw_version";
    return false;
  }
  if (!b.sensorValid) {
    reason = "sensor_valid is false";
    return false;
  }
  if (isnan(b.tempC) || isnan(b.humidityPct)) {
    reason = "Sensor value is NaN";
    return false;
  }
  if (b.tempC < -40.0f || b.tempC > 80.0f) {
    reason = "temp_c out of valid range (-40 to 80 C)";
    return false;
  }
  if (b.humidityPct < 0.0f || b.humidityPct > 100.0f) {
    reason = "humidity_pct out of valid range (0 to 100 %)";
    return false;
  }
  return true;
}

// Serialize SensorBundle using ArduinoJson v7 API and verify < 512 bytes
bool bundleToJson(const SensorBundle& b, String& out, size_t& byteLen) {
  JsonDocument doc;

  doc["schema_version"] = b.schemaVersion;
  doc["node_id"] = b.nodeId;
  doc["ts"] = b.timestamp;
  doc["fw_version"] = b.fwVersion;

  JsonObject sensors = doc["sensors"].to<JsonObject>();
  sensors["temp_c"] = roundf(b.tempC * 10.0f) / 10.0f;
  sensors["humidity_pct"] = roundf(b.humidityPct * 10.0f) / 10.0f;

  doc["time_valid"] = b.timeValid;
  doc["sensor_valid"] = b.sensorValid;

  if (doc.overflowed()) {
    Serial.println("ERROR: JsonDocument overflowed");
    return false;
  }

  out = "";
  byteLen = serializeJson(doc, out);

  if (byteLen == 0 || byteLen != out.length()) {
    Serial.println("ERROR: Serialization mismatch or empty output");
    return false;
  }

  if (byteLen >= MAX_PAYLOAD_BYTES) {
    Serial.print("ERROR: Payload exceeds 512-byte limit: ");
    Serial.println(byteLen);
    return false;
  }

  return true;
}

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
    Serial.print("ESP32 IP address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWiFi connection failed (will retry in loop)");
  }
}

bool syncNTPTime(int maxRetries = 10) {
  configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
  Serial.print("Syncing NTP time...");
  struct tm timeinfo;
  for (int i = 0; i < maxRetries; i++) {
    if (mqtt.connected()) {
      mqtt.loop();  // Keep MQTT alive during retry
    }
    if (getLocalTime(&timeinfo, 1000) && timeinfo.tm_year + 1900 >= 2024) {
      Serial.println(" OK");
      return true;
    }
    Serial.print(".");
  }
  Serial.println(" FAILED");
  return false;
}

String getIsoTimestamp(bool& timeValid) {
  struct tm timeinfo;
  if (getLocalTime(&timeinfo, 200) && timeinfo.tm_year + 1900 >= 2024) {
    char buf[25];
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
    timeValid = true;
    return String(buf);
  }
  timeValid = false;
  return "1970-01-01T00:00:00Z";
}

// Non-blocking MQTT reconnect with exponential backoff + LWT
void ensureMqttConnected() {
  if (mqtt.connected()) {
    return;
  }

  unsigned long now = millis();
  if (mqttAttemptedOnce && (now - lastMqttAttemptMs < currentBackoffMs)) {
    return;
  }

  mqttAttemptedOnce = true;
  lastMqttAttemptMs = now;

  Serial.print("Connecting to MQTT broker ");
  Serial.print(MQTT_BROKER);
  Serial.print(":");
  Serial.print(MQTT_PORT);
  Serial.print(" as ");
  Serial.print(mqttClientId);
  Serial.print(" ... ");

  const char* user = (strlen(MQTT_USER) > 0) ? MQTT_USER : nullptr;
  const char* pass = (strlen(MQTT_PASS) > 0) ? MQTT_PASS : nullptr;

  // Register LWT: retained "offline" at QoS 1 if node drops uncleanly
  bool connected = mqtt.connect(
      mqttClientId,
      user,
      pass,
      statusTopic.c_str(),
      1,
      true,
      "offline");

  if (connected) {
    Serial.println("OK");
    currentBackoffMs = MQTT_BACKOFF_MIN_MS;  // Reset backoff on success

    // Publish retained "online" status on connect
    mqtt.publish(statusTopic.c_str(), "online", true);
    Serial.print("Published retained status: online -> ");
    Serial.println(statusTopic);
  } else {
    int rc = mqtt.state();
    Serial.print("FAILED rc=");
    Serial.print(rc);
    Serial.print(" (");
    Serial.print(mqttStateText(rc));
    Serial.print(") | next retry in ");
    Serial.print(currentBackoffMs / 1000.0f, 1);
    Serial.println(" s");

    // Exponential backoff capped at 30 s
    currentBackoffMs = min(currentBackoffMs * 2, MQTT_BACKOFF_MAX_MS);
  }
}

void publishTelemetryBundle() {
  bool timeValid = false;
  String ts = getIsoTimestamp(timeValid);
  if (!timeValid) {
    Serial.println("NTP not synced; retrying briefly...");
    if (syncNTPTime(3)) {
      ts = getIsoTimestamp(timeValid);
    }
  }
  if (!timeValid) {
    Serial.println("PUBLISH SKIPPED: NTP time invalid (refusing 1970-01-01 placeholder)");
    return;
  }

  float temp = dht.readTemperature();
  float hum = dht.readHumidity();

  SensorBundle bundle;
  bundle.schemaVersion = SCHEMA_VERSION;
  bundle.nodeId = DEVICE_ID;
  bundle.timestamp = ts;
  bundle.fwVersion = FW_VERSION;
  bundle.tempC = temp;
  bundle.humidityPct = hum;
  bundle.timeValid = timeValid;
  bundle.sensorValid = (!isnan(temp) && !isnan(hum));

  String reason;
  if (!validateBundle(bundle, reason)) {
    Serial.print("PUBLISH SKIPPED: ");
    Serial.println(reason);
    return;
  }

  String payload;
  size_t payloadLen = 0;
  if (!bundleToJson(bundle, payload, payloadLen)) {
    Serial.println("PUBLISH SKIPPED: JSON serialization/size check failed");
    return;
  }

  // PubSubClient publishes at QoS 0 (non-retained for periodic telemetry)
  bool ok = mqtt.publish(telemetryTopic.c_str(), payload.c_str(), false);

  Serial.println("\n--- MQTT Telemetry Publish (QoS 0) ---");
  Serial.print("Topic        : ");
  Serial.println(telemetryTopic);
  Serial.print("Payload      : ");
  Serial.println(payload);
  Serial.print("Payload size : ");
  Serial.print(payloadLen);
  Serial.print(" / ");
  Serial.print(MAX_PAYLOAD_BYTES);
  Serial.println(" bytes");
  Serial.print("Result       : ");
  Serial.println(ok ? "OK" : "FAILED (buffer too small or disconnected)");
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nNexforz Day 12 - ESP32 MQTT Publish (SensorBundle v1)");

  dht.begin();
  delay(2000);

  connectWiFi();
  buildClientIdAndTopics();

  if (WiFi.status() == WL_CONNECTED) {
    syncNTPTime(10);
  }

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(5);
  bool bufOk = mqtt.setBufferSize(MAX_PAYLOAD_BYTES);

  Serial.print("MQTT buffer size set to ");
  Serial.print(mqtt.getBufferSize());
  Serial.print(" bytes: ");
  Serial.println(bufOk ? "OK" : "FAILED");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    unsigned long now = millis();
    if (now - lastWifiRetryMs >= WIFI_RETRY_INTERVAL_MS) {
      lastWifiRetryMs = now;
      Serial.println("WiFi lost; attempting reconnection...");
      WiFi.reconnect();
    }
    mqttAttemptedOnce = false;
    currentBackoffMs = MQTT_BACKOFF_MIN_MS;
    delay(10);
    return;
  }

  ensureMqttConnected();

  if (mqtt.connected()) {
    mqtt.loop();  // Keep alive runs every iteration without blocking

    unsigned long now = millis();
    if (lastPublishMs == 0 || (now - lastPublishMs >= PUBLISH_INTERVAL_MS)) {
      lastPublishMs = now;
      publishTelemetryBundle();
    }
  }

  delay(10);
}