#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <time.h>
#include <math.h>
#include <string.h>
#include "secrets.h"

// Hardware configuration (same as Day 7-12)
#define DHTPIN 27
#define DHTTYPE DHT11

// Firmware & SensorBundle v1 constants
const int SCHEMA_VERSION = 1;
const char* FW_VERSION = "0.13.0";
const size_t MAX_PAYLOAD_BYTES = 512;

// Safety bounds for remote commands
const unsigned long MIN_INTERVAL_S = 30;      // Allows mentor-tip test (30 s); default is 60 s
const unsigned long MAX_INTERVAL_S = 3600;
const int MIN_MIST_DURATION_S = 1;
const int MAX_MIST_DURATION_S = 60;
const bool ALLOW_REAL_REBOOT = false;         // Keep false in lab (serial simulation only)

// Idempotency ring buffer (fixed RAM, no dynamic allocations)
const size_t IDEMPOTENCY_CAPACITY = 16;
const size_t CMD_ID_MAX_LEN = 64;

// Callback staging buffer sizes
const size_t CMD_PAYLOAD_BUF_SIZE = 512;
const size_t CMD_TOPIC_BUF_SIZE = 128;

// NTP configuration (UTC)
const char* NTP_SERVER_1 = "pool.ntp.org";
const char* NTP_SERVER_2 = "time.nist.gov";

// Timers
const unsigned long WIFI_RETRY_INTERVAL_MS = 5000;
const unsigned long MQTT_BACKOFF_MIN_MS = 1000;
const unsigned long MQTT_BACKOFF_MAX_MS = 30000;

DHT dht(DHTPIN, DHTTYPE);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

// Derived at boot from ESP32 MAC and DEVICE_ID
char mqttClientId[32];
String telemetryTopic;
String statusTopic;
String commandTopic;
String commandAckTopic;

// Runtime telemetry interval (modifiable by set_interval)
unsigned long publishIntervalMs = 60000;      // Default 60 s

// Reconnect & scheduler state
unsigned long lastPublishMs = 0;
unsigned long lastWifiRetryMs = 0;
unsigned long lastMqttAttemptMs = 0;
unsigned long currentBackoffMs = MQTT_BACKOFF_MIN_MS;
bool mqttAttemptedOnce = false;

// Shared callback -> loop() handoff buffers (callback stays non-blocking)
volatile bool cmdPending = false;
volatile bool cmdTooLarge = false;
volatile unsigned int cmdPayloadLen = 0;
volatile unsigned int cmdDroppedCount = 0;
char cmdPayloadBuf[CMD_PAYLOAD_BUF_SIZE];
char cmdTopicBuf[CMD_TOPIC_BUF_SIZE];

// Idempotency table storing recently processed command_ids
char seenCmdIds[IDEMPOTENCY_CAPACITY][CMD_ID_MAX_LEN];
size_t seenCmdCount = 0;
size_t seenCmdWriteIdx = 0;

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

const char* mqttStateText(int rc) {
  switch (rc) {
    case -4: return "CONNECTION_TIMEOUT";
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

bool hasSeenCommandId(const char* cmdId) {
  for (size_t i = 0; i < seenCmdCount; i++) {
    if (strcmp(seenCmdIds[i], cmdId) == 0) {
      return true;
    }
  }
  return false;
}

void recordCommandId(const char* cmdId) {
  strncpy(seenCmdIds[seenCmdWriteIdx], cmdId, CMD_ID_MAX_LEN - 1);
  seenCmdIds[seenCmdWriteIdx][CMD_ID_MAX_LEN - 1] = '\0';
  seenCmdWriteIdx = (seenCmdWriteIdx + 1) % IDEMPOTENCY_CAPACITY;
  if (seenCmdCount < IDEMPOTENCY_CAPACITY) {
    seenCmdCount++;
  }
}

// Non-blocking MQTT callback: copy bytes, raise flag, return immediately.
// No Serial logging, JSON parsing, delays, or publish() calls here.
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  if (cmdPending) {
    cmdDroppedCount++;
    return;
  }

  size_t topicCopyLen = strlen(topic);
  if (topicCopyLen >= CMD_TOPIC_BUF_SIZE) {
    topicCopyLen = CMD_TOPIC_BUF_SIZE - 1;
  }
  memcpy(cmdTopicBuf, topic, topicCopyLen);
  cmdTopicBuf[topicCopyLen] = '\0';

  if (length >= CMD_PAYLOAD_BUF_SIZE) {
    cmdTooLarge = true;
    cmdPayloadLen = length;
    cmdPayloadBuf[0] = '\0';
    cmdPending = true;
    return;
  }

  memcpy(cmdPayloadBuf, payload, length);
  cmdPayloadBuf[length] = '\0';
  cmdPayloadLen = length;
  cmdTooLarge = false;
  cmdPending = true;
}

void buildClientIdAndTopics() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(mqttClientId, sizeof(mqttClientId), "polyhouse-%02x%02x%02x",
           mac[3], mac[4], mac[5]);

  String nodeLower = String(DEVICE_ID);
  nodeLower.toLowerCase();

  String base = "nexforz/polyhouse/" + nodeLower;
  telemetryTopic = base + "/telemetry";
  statusTopic = base + "/status";
  commandTopic = base + "/command";
  commandAckTopic = base + "/command/ack";

  Serial.print("MQTT Client ID  : ");
  Serial.println(mqttClientId);
  Serial.print("Telemetry Topic : ");
  Serial.println(telemetryTopic);
  Serial.print("Status Topic    : ");
  Serial.println(statusTopic);
  Serial.print("Command Topic   : ");
  Serial.println(commandTopic);
  Serial.print("ACK Topic       : ");
  Serial.println(commandAckTopic);
}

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
    return false;
  }

  out = "";
  byteLen = serializeJson(doc, out);
  return (byteLen > 0 && byteLen == out.length() && byteLen < MAX_PAYLOAD_BYTES);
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
      mqtt.loop();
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

// Publish command ACK to nexforz/polyhouse/{node_id}/command/ack
void publishCommandAck(const char* cmdId, const char* cmdName,
                       const char* status, const char* message) {
  bool timeValid = false;
  String ts = getIsoTimestamp(timeValid);

  JsonDocument doc;
  doc["schema_version"] = SCHEMA_VERSION;
  doc["node_id"] = DEVICE_ID;
  if (cmdId != nullptr && cmdId[0] != '\0') {
    doc["command_id"] = cmdId;
  } else {
    doc["command_id"] = nullptr;
  }
  if (cmdName != nullptr && cmdName[0] != '\0') {
    doc["cmd"] = cmdName;
  } else {
    doc["cmd"] = nullptr;
  }
  doc["status"] = status;
  doc["message"] = message;
  doc["interval_s"] = publishIntervalMs / 1000UL;
  doc["ts"] = ts;
  doc["time_valid"] = timeValid;

  if (doc.overflowed()) {
    Serial.println("ACK ERROR: JsonDocument overflowed");
    return;
  }

  String ackJson;
  size_t len = serializeJson(doc, ackJson);
  if (len == 0 || len >= MAX_PAYLOAD_BYTES) {
    Serial.println("ACK ERROR: Serialized ACK empty or exceeds 512 bytes");
    return;
  }

  // PubSubClient publishes at QoS 0
  bool ok = mqtt.publish(commandAckTopic.c_str(), ackJson.c_str(), false);

  Serial.print("ACK -> ");
  Serial.println(commandAckTopic);
  Serial.print("ACK payload (");
  Serial.print(len);
  Serial.print(" B): ");
  Serial.println(ackJson);
  Serial.print("ACK publish: ");
  Serial.println(ok ? "OK" : "FAILED");
}

// Deferred command validation, idempotency check, and safe execution in loop()
void processPendingCommand() {
  if (cmdDroppedCount > 0) {
    unsigned int dropped = cmdDroppedCount;
    cmdDroppedCount = 0;
    Serial.print("WARN: Dropped overlapping command message(s): ");
    Serial.println(dropped);
  }

  if (!cmdPending) {
    return;
  }

  // Copy staged data locally and clear flag quickly
  char localTopic[CMD_TOPIC_BUF_SIZE];
  char localPayload[CMD_PAYLOAD_BUF_SIZE];
  bool tooLarge = cmdTooLarge;
  unsigned int payloadLen = cmdPayloadLen;

  strncpy(localTopic, cmdTopicBuf, CMD_TOPIC_BUF_SIZE - 1);
  localTopic[CMD_TOPIC_BUF_SIZE - 1] = '\0';
  strncpy(localPayload, cmdPayloadBuf, CMD_PAYLOAD_BUF_SIZE - 1);
  localPayload[CMD_PAYLOAD_BUF_SIZE - 1] = '\0';
  cmdPending = false;

  Serial.println("\n================ INCOMING COMMAND ================");
  Serial.print("Topic   : ");
  Serial.println(localTopic);
  Serial.print("Bytes   : ");
  Serial.println(payloadLen);

  // Reject messages outside exact per-node command topic
  if (strcmp(localTopic, commandTopic.c_str()) != 0) {
    Serial.println("REJECTED: Unexpected command topic");
    return;
  }

  if (tooLarge) {
    Serial.println("REJECTED: Command payload exceeds 512-byte buffer");
    publishCommandAck(nullptr, nullptr, "error", "payload exceeds 512-byte limit");
    return;
  }

  Serial.print("Payload : ");
  Serial.println(localPayload);

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, localPayload);
  if (err || doc.overflowed() || !doc.is<JsonObject>()) {
    Serial.print("REJECTED: Invalid JSON (");
    Serial.print(err ? err.c_str() : "not an object or overflow");
    Serial.println(")");
    publishCommandAck(nullptr, nullptr, "error", "invalid JSON object");
    return;
  }

  // Required field 1: command_id (non-empty string, <= 63 chars)
  if (!doc["command_id"].is<const char*>()) {
    Serial.println("REJECTED: Missing or non-string command_id");
    publishCommandAck(nullptr, doc["cmd"] | nullptr, "error",
                      "missing or invalid command_id");
    return;
  }
  const char* cmdId = doc["command_id"].as<const char*>();
  size_t cmdIdLen = strlen(cmdId);
  if (cmdIdLen == 0 || cmdIdLen >= CMD_ID_MAX_LEN) {
    Serial.println("REJECTED: command_id length out of bounds (1-63 chars)");
    publishCommandAck(nullptr, doc["cmd"] | nullptr, "error",
                      "command_id length must be 1-63 chars");
    return;
  }

  // Required field 2: cmd (non-empty string)
  if (!doc["cmd"].is<const char*>()) {
    Serial.println("REJECTED: Missing or non-string cmd");
    publishCommandAck(cmdId, nullptr, "error", "missing or invalid cmd");
    return;
  }
  const char* cmd = doc["cmd"].as<const char*>();

  // Idempotency gate: ignore duplicate command_ids (QoS 1 may re-deliver)
  if (hasSeenCommandId(cmdId)) {
    Serial.print("IGNORED: Duplicate command_id ");
    Serial.println(cmdId);
    publishCommandAck(cmdId, cmd, "duplicate_ignored",
                      "command_id already processed; skipped");
    Serial.println("==================================================\n");
    return;
  }

  // Strict whitelist dispatch (serial log only in lab)
  if (strcmp(cmd, "set_interval") == 0) {
    if (!doc["seconds"].is<int>()) {
      Serial.println("REJECTED: set_interval requires integer 'seconds'");
      publishCommandAck(cmdId, cmd, "error",
                        "set_interval requires integer seconds");
    } else {
      long seconds = doc["seconds"].as<long>();
      if (seconds < (long)MIN_INTERVAL_S || seconds > (long)MAX_INTERVAL_S) {
        Serial.println("REJECTED: seconds out of allowed range (30-3600)");
        publishCommandAck(cmdId, cmd, "error",
                          "seconds must be between 30 and 3600");
      } else {
        unsigned long oldSec = publishIntervalMs / 1000UL;
        publishIntervalMs = (unsigned long)seconds * 1000UL;
        recordCommandId(cmdId);

        char msg[80];
        snprintf(msg, sizeof(msg), "interval updated from %lu s to %ld s",
                 oldSec, seconds);
        Serial.print("EXECUTED: ");
        Serial.println(msg);
        publishCommandAck(cmdId, cmd, "ok", msg);
      }
    }
  } else if (strcmp(cmd, "mist_pulse") == 0) {
    if (!doc["duration_s"].is<int>()) {
      Serial.println("REJECTED: mist_pulse requires integer 'duration_s'");
      publishCommandAck(cmdId, cmd, "error",
                        "mist_pulse requires integer duration_s");
    } else {
      int durationS = doc["duration_s"].as<int>();
      if (durationS < MIN_MIST_DURATION_S || durationS > MAX_MIST_DURATION_S) {
        Serial.println("REJECTED: duration_s out of range (1-60)");
        publishCommandAck(cmdId, cmd, "error",
                          "duration_s must be between 1 and 60");
      } else {
        recordCommandId(cmdId);

        char msg[80];
        snprintf(msg, sizeof(msg),
                 "[SIMULATED] mist relay ON for %d s (no physical GPIO driven)",
                 durationS);
        Serial.print("EXECUTED: ");
        Serial.println(msg);
        publishCommandAck(cmdId, cmd, "ok", msg);
      }
    }
  } else if (strcmp(cmd, "get_status") == 0) {
    recordCommandId(cmdId);
    char msg[96];
    snprintf(msg, sizeof(msg),
             "uptime=%lus rssi=%ddBm interval=%lus seen_ids=%u",
             millis() / 1000UL,
             WiFi.RSSI(),
             publishIntervalMs / 1000UL,
             (unsigned int)seenCmdCount);
    Serial.print("EXECUTED: get_status -> ");
    Serial.println(msg);
    publishCommandAck(cmdId, cmd, "ok", msg);
  } else if (strcmp(cmd, "reboot") == 0) {
    recordCommandId(cmdId);
    if (ALLOW_REAL_REBOOT) {
      Serial.println("EXECUTED: reboot requested; restarting ESP32");
      publishCommandAck(cmdId, cmd, "ok", "restarting now");
      mqtt.loop();
      delay(200);
      ESP.restart();
    } else {
      const char* msg = "[SIMULATED] reboot accepted (ESP.restart disabled in lab)";
      Serial.print("EXECUTED: ");
      Serial.println(msg);
      publishCommandAck(cmdId, cmd, "ok", msg);
    }
  } else {
    // Reject non-whitelisted / potentially malicious commands (e.g. format_spiffs)
    Serial.print("REJECTED: Command not in whitelist: ");
    Serial.println(cmd);
    publishCommandAck(cmdId, cmd, "error", "unknown or non-whitelisted command");
  }

  Serial.println("==================================================\n");
}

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
    currentBackoffMs = MQTT_BACKOFF_MIN_MS;

    mqtt.publish(statusTopic.c_str(), "online", true);

    // Subscribe to exact per-node command topic at QoS 1 (no wildcard '#')
    bool subOk = mqtt.subscribe(commandTopic.c_str(), 1);
    Serial.print("Subscribe (QoS 1) ");
    Serial.print(commandTopic);
    Serial.print(" ... ");
    Serial.println(subOk ? "OK" : "FAILED");
  } else {
    int rc = mqtt.state();
    Serial.print("FAILED rc=");
    Serial.print(rc);
    Serial.print(" (");
    Serial.print(mqttStateText(rc));
    Serial.print(") | next retry in ");
    Serial.print(currentBackoffMs / 1000.0f, 1);
    Serial.println(" s");

    currentBackoffMs = min(currentBackoffMs * 2, MQTT_BACKOFF_MAX_MS);
  }
}

void publishTelemetryBundle() {
  bool timeValid = false;
  String ts = getIsoTimestamp(timeValid);
  if (!timeValid) {
    if (syncNTPTime(3)) {
      ts = getIsoTimestamp(timeValid);
    }
  }
  if (!timeValid) {
    Serial.println("TELEMETRY SKIPPED: NTP time invalid");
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
    Serial.print("TELEMETRY SKIPPED: ");
    Serial.println(reason);
    return;
  }

  String payload;
  size_t payloadLen = 0;
  if (!bundleToJson(bundle, payload, payloadLen)) {
    Serial.println("TELEMETRY SKIPPED: JSON serialization/size check failed");
    return;
  }

  bool ok = mqtt.publish(telemetryTopic.c_str(), payload.c_str(), false);

  Serial.print("[Telemetry every ");
  Serial.print(publishIntervalMs / 1000UL);
  Serial.print(" s] ");
  Serial.print(payloadLen);
  Serial.print(" / ");
  Serial.print(MAX_PAYLOAD_BYTES);
  Serial.print(" B -> ");
  Serial.println(ok ? "OK" : "FAILED");
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\nNexforz Day 13 - MQTT Subscribe & Remote Commands");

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
  mqtt.setCallback(mqttCallback);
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
    mqtt.loop();               // Fast non-blocking MQTT poll + callback trigger
    processPendingCommand();   // Deferred JSON parse, validation, idempotency, ACK

    unsigned long now = millis();
    if (lastPublishMs == 0 || (now - lastPublishMs >= publishIntervalMs)) {
      lastPublishMs = now;
      publishTelemetryBundle();
    }
  }

  delay(10);
}