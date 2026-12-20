#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <time.h>
#include <math.h>
#include "secrets.h"

// Hardware configuration (verified on Day 7)
#define DHTPIN 27
#define DHTTYPE DHT11

// Firmware & schema constants
const int SCHEMA_VERSION = 1;
const char* FW_VERSION = "0.8.0";
const size_t MAX_PAYLOAD_BYTES = 512;

// Nexforz IoT Lab endpoint
const char* TELEMETRY_URL =
    "https://careers.nexforz.com/api/iot-lab/v1/telemetry";

// NTP configuration (UTC)
const char* NTP_SERVER_1 = "pool.ntp.org";
const char* NTP_SERVER_2 = "time.nist.gov";

// Timers
const unsigned long POST_INTERVAL = 60000;
const unsigned long RECONNECT_INTERVAL = 5000;
unsigned long lastSend = 0;
unsigned long lastReconnectAttempt = 0;

DHT dht(DHTPIN, DHTTYPE);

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

// Validate required fields before serializing or uploading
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

// Serialize SensorBundle into compact JSON and verify buffer safety & < 512 bytes
bool bundleToJson(const SensorBundle& b, String& out, size_t& byteLen) {
  StaticJsonDocument<384> doc;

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
    Serial.println("ERROR: StaticJsonDocument overflowed!");
    return false;
  }

  out = "";
  byteLen = serializeJson(doc, out);

  if (byteLen == 0 || byteLen != out.length()) {
    Serial.println("ERROR: Serialization buffer mismatch or empty output");
    return false;
  }

  if (out.length() >= MAX_PAYLOAD_BYTES) {
    Serial.print("ERROR: Payload exceeds 512-byte MQTT limit: ");
    Serial.println(out.length());
    return false;
  }

  return true;
}

// Deserialize JSON back into a SensorBundle with strict required-field & type checks
bool jsonToBundle(const String& json, SensorBundle& b) {
  StaticJsonDocument<384> doc;

  DeserializationError err = deserializeJson(doc, json);

  if (err) {
    Serial.print("Deserialize error: ");
    Serial.println(err.c_str());
    return false;
  }

  if (doc.overflowed()) return false;

  if (!doc["schema_version"].is<int>() ||
      doc["schema_version"].as<int>() != SCHEMA_VERSION) {
    return false;
  }

  if (!doc["node_id"].is<const char*>() ||
      !doc["ts"].is<const char*>() ||
      !doc["fw_version"].is<const char*>()) {
    return false;
  }

  if (!doc["sensors"].is<JsonObject>()) return false;

  JsonObject sensors = doc["sensors"];

  if (!sensors["temp_c"].is<float>() ||
      !sensors["humidity_pct"].is<float>() ||
      !doc["time_valid"].is<bool>() ||
      !doc["sensor_valid"].is<bool>()) {
    return false;
  }

  b.schemaVersion = doc["schema_version"].as<int>();
  b.nodeId = doc["node_id"].as<String>();
  b.timestamp = doc["ts"].as<String>();
  b.fwVersion = doc["fw_version"].as<String>();
  b.tempC = sensors["temp_c"].as<float>();
  b.humidityPct = sensors["humidity_pct"].as<float>();
  b.timeValid = doc["time_valid"].as<bool>();
  b.sensorValid = doc["sensor_valid"].as<bool>();

  String reason;
  return validateBundle(b, reason);
}

// Startup self-tests: Round-trip, Invalid bundle, and independent NaN rejection
void runStartupUnitTests() {
  Serial.println("\n================ DAY 8 UNIT TESTS ================");

  // Test 1: Round-trip serialize -> deserialize
  SensorBundle original = {
    SCHEMA_VERSION,
    DEVICE_ID,
    "2026-12-20T07:50:00Z",
    FW_VERSION,
    31.2f,
    52.0f,
    true,
    true
  };

  String json;
  size_t len = 0;
  bool serOk = bundleToJson(original, json, len);

  Serial.println("[Test 1] Round-Trip Serialize / Deserialize");
  Serial.print("Serialized JSON: ");
  Serial.println(json);
  Serial.print("Payload size: ");
  Serial.print(len);
  Serial.print(" / ");
  Serial.print(MAX_PAYLOAD_BYTES);
  Serial.println(" bytes");

  SensorBundle decoded;
  bool deserOk = serOk && jsonToBundle(json, decoded);
  bool fieldsMatch =
      deserOk &&
      decoded.schemaVersion == original.schemaVersion &&
      decoded.nodeId == original.nodeId &&
      decoded.timestamp == original.timestamp &&
      decoded.fwVersion == original.fwVersion &&
      fabs(decoded.tempC - original.tempC) < 0.01f &&
      fabs(decoded.humidityPct - original.humidityPct) < 0.01f &&
      decoded.timeValid == original.timeValid &&
      decoded.sensorValid == original.sensorValid;

  Serial.print("Round-trip result: ");
  Serial.println(fieldsMatch ? "PASS" : "FAIL");

  // Test 2: Invalid bundle rejection (sensorValid = false)
  Serial.println("\n[Test 2] Invalid Bundle Rejection");
  SensorBundle invalidBundle = original;
  invalidBundle.sensorValid = false;

  String reason;
  bool isValid = validateBundle(invalidBundle, reason);
  if (!isValid) {
    Serial.print("PASS - Invalid bundle rejected locally (");
    Serial.print(reason);
    Serial.println("). Cloud upload skipped.");
  } else {
    Serial.println("FAIL - Invalid bundle was not rejected!");
  }

  // Test 3: Independent NaN rejection (sensorValid = true, tempC = NAN)
  SensorBundle nanTest = original;
  nanTest.tempC = NAN;
  nanTest.sensorValid = true;

  String nanReason;
  bool nanAccepted = validateBundle(nanTest, nanReason);

  Serial.print("\nNaN rejection test: ");
  Serial.print(!nanAccepted ? "PASS" : "FAIL");
  if (!nanAccepted) {
    Serial.print(" (");
    Serial.print(nanReason);
    Serial.print(")");
  }
  Serial.println();

  Serial.println("==================================================\n");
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
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWiFi connection failed");
  }
}

bool syncNTPTime() {
  configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
  Serial.print("Syncing NTP time...");
  struct tm timeinfo;
  for (int i = 0; i < 10; i++) {
    if (getLocalTime(&timeinfo, 1000)) {
      Serial.println(" OK");
      return true;
    }
    Serial.print(".");
  }
  Serial.println(" FAILED (time_valid will be false)");
  return false;
}

String getIsoTimestamp(bool& timeValid) {
  struct tm timeinfo;
  if (getLocalTime(&timeinfo, 500) && timeinfo.tm_year + 1900 >= 2024) {
    char buf[25];
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
    timeValid = true;
    return String(buf);
  }
  timeValid = false;
  return "1970-01-01T00:00:00Z";
}

void sendTelemetryBundle() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected; telemetry skipped");
    return;
  }

  // Ensure NTP time is synced before uploading (do not upload 1970-01-01 placeholder)
  bool timeValid = false;
  String ts = getIsoTimestamp(timeValid);
  if (!timeValid) {
    Serial.println("NTP not synced yet; retrying...");
    if (syncNTPTime()) {
      ts = getIsoTimestamp(timeValid);
    }
  }
  if (!timeValid) {
    Serial.println("UPLOAD REJECTED: NTP time invalid (refusing to upload 1970-01-01 placeholder)");
    return;
  }

  // Read DHT11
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

  // Gate 1: Validate fields before upload
  String reason;
  if (!validateBundle(bundle, reason)) {
    Serial.print("UPLOAD REJECTED: ");
    Serial.println(reason);
    return;
  }

  // Gate 2: Serialize and verify buffer safety & < 512 bytes
  String payload;
  size_t payloadLen = 0;
  if (!bundleToJson(bundle, payload, payloadLen)) {
    Serial.println("UPLOAD REJECTED: Serialization or size check failed");
    return;
  }

  Serial.println("\n--- Live SensorBundle Telemetry ---");
  Serial.println(payload);
  Serial.print("Payload size: ");
  Serial.print(payloadLen);
  Serial.print(" / ");
  Serial.print(MAX_PAYLOAD_BYTES);
  Serial.println(" bytes");

  WiFiClientSecure client;
  client.setInsecure();  // Temporary TLS setting until CA pinning

  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(10000);

  if (!http.begin(client, TELEMETRY_URL)) {
    Serial.println("ERROR: HTTPS initialization failed");
    return;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Iot-Lab-Key", IOT_LAB_API_KEY);

  int code = http.POST(payload);
  Serial.print("HTTP response: ");
  Serial.println(code);

  if (code == 200 || code == 202) {
    Serial.println("SUCCESS: Telemetry bundle accepted");
    Serial.println(http.getString());
  } else if (code == 401 || code == 403) {
    Serial.println("ERROR: Invalid, inactive, or missing API key");
    Serial.println(http.getString());
  } else if (code == 422) {
    Serial.println("ERROR: Server rejected payload schema (422)");
    Serial.println(http.getString());
  } else if (code < 0) {
    Serial.print("Connection error: ");
    Serial.println(http.errorToString(code));
  } else {
    Serial.println("Server returned an HTTP error");
    Serial.println(http.getString());
  }

  http.end();
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\nNexforz Day 8 - SensorBundle JSON Schema");

  // Run local serialization, deserialization, and validation tests
  runStartupUnitTests();

  dht.begin();
  delay(2000);

  connectWiFi();
  if (WiFi.status() == WL_CONNECTED) {
    syncNTPTime();
  }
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

  if (lastSend == 0 || millis() - lastSend >= POST_INTERVAL) {
    lastSend = millis();
    sendTelemetryBundle();
  }

  delay(100);
}