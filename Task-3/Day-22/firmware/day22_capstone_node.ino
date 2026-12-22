#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ArduinoOTA.h>
#include <DHT.h>
#include <time.h>
#include <math.h>
#include <string.h>
#include <ctype.h>
#include "esp_sleep.h"

#include "secrets.h"
#include "config_manager.h"
#include "ca_certs.h"
#include "cloud_transport.h"

// ============================================================================
// CAPSTONE BUILD FLAGS
// 1) Demo on USB power first with ENABLE_DEEP_SLEEP = 0 (enables OTA & Serial CLI)
// 2) Flip ENABLE_DEEP_SLEEP = 1 for battery/55 s sleep cycle benchmark (<10 s wake)
// 3) Flip NEXFORZ_PLATFORM  = 1 to enable CA-verified HTTPS fallback/cloud POST
// ============================================================================
#define ENABLE_DEEP_SLEEP   1
#define NEXFORZ_PLATFORM    1

#define DHTPIN              27
#define DHTTYPE             DHT11   // Change to DHT22 for field polyhouse sensor
#define FACTORY_RESET_PIN   0       // Onboard BOOT button (hold 5 s while awake)

const char*         FW_VERSION             = "1.0.0";
const int           TELEMETRY_SCHEMA_VER   = 1;
const unsigned long CMD_LISTEN_WINDOW_MS   = 1000;  // Listen for queued QoS 1 cmds before sleep
const unsigned long RESET_HOLD_MS          = 5000;
const unsigned long WIFI_RETRY_MS          = 10000;
const unsigned long MQTT_RETRY_MS          = 5000;

// Persistent metrics across ESP32 Deep Sleep cycles (stored in RTC slow memory)
RTC_DATA_ATTR uint32_t rtcBootCount        = 0;
RTC_DATA_ATTR uint32_t rtcWifiReconnects   = 0;
RTC_DATA_ATTR uint32_t rtcMqttFailures     = 0;
RTC_DATA_ATTR uint32_t rtcHttpFallbacks    = 0;
RTC_DATA_ATTR uint32_t rtcDhtTotal         = 0;
RTC_DATA_ATTR uint32_t rtcDhtFailed        = 0;

DHT              dht(DHTPIN, DHTTYPE);
NodeConfig       cfg;
WiFiClient       plainClient;
WiFiClientSecure tlsClient;
PubSubClient     mqtt;

char mqttClientId[32];
char telemetryTopic[96];
char diagTopic[96];
char statusTopic[96];
char cmdTopic[96];
char ackTopic[96];
char payloadBuf[512];

IotLabMqttTransport  mqttTransport(mqtt, telemetryTopic);
IotLabHttpsTransport httpsTransport(IOT_LAB_URL, IOT_LAB_API_KEY, HTTPS_ROOT_CA_PEM);

bool          firstCycleDone  = false;
bool          wasWifiUp       = false;
unsigned long wakeStartMs     = 0;
unsigned long lastCycleMs     = 0;
unsigned long lastWifiRetryMs = 0;
unsigned long lastMqttRetryMs = 0;

// Command queue + 16-slot idempotency ring buffer (Day 13)
volatile bool cmdPending = false;
char          cmdRawBuf[256];
char          seenCmdIds[16][32];
size_t        seenCmdIdx = 0;

// Factory reset & USB serial CLI
bool          btnWasDown  = false;
unsigned long btnDownMs   = 0;
char          serialBuf[512];
size_t        serialLen   = 0;

void buildLowercaseId(const char* src, char* dst, size_t dstSize) {
  size_t i = 0;
  for (; src[i] != '\0' && i < dstSize - 1; i++) {
    dst[i] = (char)tolower((unsigned char)src[i]);
  }
  dst[i] = '\0';
}

bool isValidOtaPassword(const char* pw) {
  return pw != nullptr && strlen(pw) >= 8 && strcmp(pw, "CHANGE_ME_OTA_PASSWORD") != 0;
}

void setupOTA() {
  if (!isValidOtaPassword(OTA_PASSWORD)) {
    Serial.println("[OTA] DISABLED: Set a unique OTA_PASSWORD (>= 8 chars) in secrets.h");
    return;
  }
  ArduinoOTA.setHostname(cfg.nodeId);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() { Serial.println("[OTA] Update starting..."); });
  ArduinoOTA.onEnd([]()   { Serial.println("[OTA] Update complete; rebooting."); });
  ArduinoOTA.onError([](ota_error_t err) { Serial.printf("[OTA] Error[%u]\n", (unsigned)err); });
  ArduinoOTA.begin();
  Serial.printf("[OTA] Ready (passworded) | hostname=%s.local\n", cfg.nodeId);
}

bool getIsoTime(char* out, size_t outSize) {
  struct tm ti;
  if (getLocalTime(&ti, 150) && ti.tm_year + 1900 >= 2024) {
    strftime(out, outSize, "%Y-%m-%dT%H:%M:%SZ", &ti);
    return true;
  }
  strncpy(out, "1970-01-01T00:00:00Z", outSize - 1);
  out[outSize - 1] = '\0';
  return false;
}

bool ensureTimeSynced() {
  // RTC preserves epoch across deep sleep; skip slow NTP wait if clock is already valid
  char probe[25];
  if (getIsoTime(probe, sizeof(probe))) {
    return true;
  }
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  Serial.print("[TIME] Syncing NTP...");
  struct tm ti;
  for (int i = 0; i < 10; i++) {
    if (getLocalTime(&ti, 500) && ti.tm_year + 1900 >= 2024) {
      Serial.println(" OK");
      return true;
    }
    Serial.print(".");
  }
  Serial.println(" FAILED");
  return false;
}

bool connectWiFi(unsigned long timeoutMs = 8000) {
  WiFi.mode(WIFI_STA);
  WiFi.begin(cfg.wifiSsid, cfg.wifiPass);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) {
    delay(150);
  }
  if (WiFi.status() == WL_CONNECTED) {
    wasWifiUp = true;
    Serial.printf("[WIFI] Connected in %lu ms | IP=%s | RSSI=%d dBm\n",
                  millis() - t0, WiFi.localIP().toString().c_str(), WiFi.RSSI());
    return true;
  }
  rtcWifiReconnects++;
  Serial.printf("[WIFI] Connect failed after %lu ms\n", millis() - t0);
  return false;
}

bool isDuplicateCmdId(const char* id) {
  for (size_t i = 0; i < 16; i++) {
    if (seenCmdIds[i][0] != '\0' && strcmp(seenCmdIds[i], id) == 0) return true;
  }
  copyStr(seenCmdIds[seenCmdIdx], sizeof(seenCmdIds[0]), id);
  seenCmdIdx = (seenCmdIdx + 1) % 16;
  return false;
}

void publishAck(const char* cmdId, const char* cmd, const char* status,
                const char* detail, bool persisted) {
  JsonDocument doc;
  doc["command_id"]        = cmdId;
  doc["cmd"]               = cmd;
  doc["node_id"]           = cfg.nodeId;
  doc["status"]            = status;
  doc["detail"]            = detail;
  doc["persisted"]         = persisted;
  doc["sample_interval_s"] = cfg.sampleIntervalSec;

  char out[320];
  size_t n = serializeJson(doc, out, sizeof(out));
  if (n > 0 && n < sizeof(out)) {
    mqtt.publish(ackTopic, reinterpret_cast<const uint8_t*>(out), n, false);
    Serial.printf("[ACK] %s\n", out);
  }
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  (void)topic;
  if (cmdPending) return;
  size_t n = (length < sizeof(cmdRawBuf) - 1) ? length : sizeof(cmdRawBuf) - 1;
  memcpy(cmdRawBuf, payload, n);
  cmdRawBuf[n] = '\0';
  cmdPending   = true;
}

void processPendingCommand() {
  cmdPending = false;
  Serial.printf("[CMD] Received: %s\n", cmdRawBuf);

  JsonDocument doc;
  if (deserializeJson(doc, cmdRawBuf)) {
    Serial.println("[CMD] Invalid JSON ignored");
    return;
  }
  const char* cmdId = doc["command_id"].is<const char*>() ? doc["command_id"].as<const char*>() : "";
  const char* cmd   = doc["cmd"].is<const char*>()        ? doc["cmd"].as<const char*>()        : "";
  if (cmdId[0] == '\0' || cmd[0] == '\0') {
    publishAck("unknown", cmd, "rejected", "missing command_id or cmd", false);
    return;
  }
  if (isDuplicateCmdId(cmdId)) {
    publishAck(cmdId, cmd, "ignored", "duplicate command_id", false);
    return;
  }

  if (strcmp(cmd, "set_interval") == 0 && doc["value"].is<int>()) {
    int sec = doc["value"].as<int>();
    if (sec < MIN_INTERVAL_SEC || sec > MAX_INTERVAL_SEC) {
      publishAck(cmdId, cmd, "rejected", "value must be 30..3600", false);
      return;
    }
    if (saveSampleInterval((uint32_t)sec)) {
      cfg.sampleIntervalSec = (uint32_t)sec;
      publishAck(cmdId, cmd, "ok", "interval persisted to NVS", true);
    } else {
      publishAck(cmdId, cmd, "error", "NVS write failed", false);
    }
  } else if (strcmp(cmd, "get_status") == 0) {
    char detail[96];
    snprintf(detail, sizeof(detail), "boot=%lu heap=%u rssi=%ddBm iv=%lus",
             (unsigned long)rtcBootCount, ESP.getFreeHeap(), WiFi.RSSI(),
             (unsigned long)cfg.sampleIntervalSec);
    publishAck(cmdId, cmd, "ok", detail, false);
  } else {
    publishAck(cmdId, cmd, "rejected", "command not whitelisted", false);
  }
}

bool ensureMqttConnected() {
  if (mqtt.connected()) return true;
  const char* user = cfg.mqttUser[0] ? cfg.mqttUser : nullptr;
  const char* pass = (user && cfg.mqttPass[0]) ? cfg.mqttPass : nullptr;

  if (cfg.mqttTls && !isPemReady(MQTT_ROOT_CA_PEM)) {
    Serial.println("[MQTT] TLS BLOCKED: Paste broker CA PEM in ca_certs.h");
    return false;
  }
  // LWT: QoS 1, retained "offline"
  if (mqtt.connect(mqttClientId, user, pass, statusTopic, 1, true, "offline")) {
    mqtt.publish(statusTopic, "online", true);
    mqtt.subscribe(cmdTopic, 1);
    return true;
  }
  rtcMqttFailures++;
  Serial.printf("[MQTT] Connect FAILED rc=%d\n", mqtt.state());
  return false;
}

void runTelemetryCycle() {
  char ts[25];
  bool timeValid = ensureTimeSynced() && getIsoTime(ts, sizeof(ts));

  rtcDhtTotal++;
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
  if (!sensorValid) rtcDhtFailed++;

  // Build SensorBundle v1 JSON
  if (timeValid && sensorValid) {
    JsonDocument doc;
    doc["schema_version"] = TELEMETRY_SCHEMA_VER;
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
      bool mqttOk = ensureMqttConnected() && mqttTransport.publishTelemetry(payloadBuf, len);
      Serial.printf("[%s] %s (%u B): %s\n",
                    mqttTransport.name(), mqttOk ? "OK" : "FAIL", (unsigned)len, payloadBuf);

      // Cloud HTTPS transport: runs when NEXFORZ_PLATFORM == 1 (primary cloud or MQTT fallback)
#if NEXFORZ_PLATFORM
      if (!mqttOk) {
        rtcHttpFallbacks++;
        Serial.println("[FAILOVER] MQTT unavailable -> falling back to IotLabHttpsTransport");
      }
      httpsTransport.publishTelemetry(payloadBuf, len);
#endif
    }
  } else {
    Serial.printf("[SKIP] time_valid=%s sensor_valid=%s\n",
                  timeValid ? "true" : "false", sensorValid ? "true" : "false");
  }

  // Publish Day 20 / Day 22 soak diagnostics
  if (mqtt.connected()) {
    float failPct = (rtcDhtTotal > 0) ? (100.0f * rtcDhtFailed / rtcDhtTotal) : 0.0f;
    JsonDocument diag;
    diag["ts"]              = ts;
    diag["node_id"]         = cfg.nodeId;
    diag["fw_version"]      = FW_VERSION;
    diag["boot_count"]      = rtcBootCount;
    diag["active_ms"]       = millis() - wakeStartMs;
    diag["sleep_enabled"]   = (ENABLE_DEEP_SLEEP == 1);
    diag["rssi_dbm"]        = WiFi.RSSI();
    diag["free_heap"]       = ESP.getFreeHeap();
    diag["min_free_heap"]   = ESP.getMinFreeHeap();
    diag["wifi_reconnects"] = rtcWifiReconnects;
    diag["mqtt_failures"]   = rtcMqttFailures;
    diag["http_fallbacks"]  = rtcHttpFallbacks;
    diag["dht_total"]       = rtcDhtTotal;
    diag["dht_failed"]      = rtcDhtFailed;
    diag["dht_fail_pct"]    = roundf(failPct * 10.0f) / 10.0f;

    size_t dlen = serializeJson(diag, payloadBuf, sizeof(payloadBuf));
    if (dlen > 0 && dlen < sizeof(payloadBuf)) {
      mqtt.publish(diagTopic, reinterpret_cast<const uint8_t*>(payloadBuf), dlen, false);
      Serial.printf("[DIAG] %s\n", payloadBuf);
    }
  }
}

void enterDeepSleep() {
  // Drain incoming QoS 1 commands briefly before sleeping
  unsigned long listenStart = millis();
  while (millis() - listenStart < CMD_LISTEN_WINDOW_MS) {
    if (mqtt.connected()) {
      mqtt.loop();
      if (cmdPending) processPendingCommand();
    }
    delay(20);
  }

  if (mqtt.connected()) {
    mqtt.disconnect();
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  unsigned long activeMs = millis() - wakeStartMs;
  uint64_t cycleMs = (uint64_t)cfg.sampleIntervalSec * 1000ULL;
  // Target 55 s sleep inside a 60 s cycle (or sampleIntervalSec - active window, min 5 s)
  uint64_t sleepMs = (cycleMs > activeMs + 5000ULL) ? (cycleMs - activeMs) : 5000ULL;

  Serial.printf("[SLEEP] Active window=%lu ms (<10000 ms target) | Deep sleep=%llu ms\n",
                activeMs, (unsigned long long)sleepMs);
  Serial.flush();

  esp_sleep_enable_timer_wakeup(sleepMs * 1000ULL);
  esp_deep_sleep_start();
}

void checkFactoryResetButton() {
  bool down = (digitalRead(FACTORY_RESET_PIN) == LOW);
  if (down) {
    if (!btnWasDown) { btnWasDown = true; btnDownMs = millis(); }
    if (millis() - btnDownMs >= RESET_HOLD_MS) {
      Serial.println("[RESET] Clearing NVS 'polyhouse' & restarting...");
      factoryResetNvs();
      delay(300);
      ESP.restart();
    }
  } else {
    btnWasDown = false;
  }
}

void handleSerialCommands() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      serialBuf[serialLen] = '\0';
      if (strcasecmp(serialBuf, "dump_config") == 0) {
        dumpConfig(cfg);
      } else if (strcasecmp(serialBuf, "factory_reset") == 0) {
        factoryResetNvs();
        ESP.restart();
      } else if (strcasecmp(serialBuf, "reboot") == 0) {
        ESP.restart();
      }
      serialLen = 0;
    } else if (serialLen < sizeof(serialBuf) - 1) {
      serialBuf[serialLen++] = c;
    }
  }
}

void setup() {
  wakeStartMs = millis();
  rtcBootCount++;

  Serial.begin(115200);
  delay(ENABLE_DEEP_SLEEP ? 300 : 1800);

  pinMode(FACTORY_RESET_PIN, INPUT_PULLUP);
  dht.begin();

  Serial.printf("\nNexforz Day 22 Capstone | FW %s | Boot #%lu | DeepSleep=%s\n",
                FW_VERSION, (unsigned long)rtcBootCount,
                ENABLE_DEEP_SLEEP ? "ON" : "OFF (USB/OTA Debug)");

  if (!loadConfig(cfg)) {
    Serial.println("[ERR] NVS 'polyhouse' empty — provision via Day 19 sketch first.");
    while (true) delay(1000);
  }

  char lowerId[40];
  buildLowercaseId(cfg.nodeId, lowerId, sizeof(lowerId));
  snprintf(telemetryTopic, sizeof(telemetryTopic), "nexforz/polyhouse/%s/telemetry", lowerId);
  snprintf(diagTopic,      sizeof(diagTopic),      "nexforz/polyhouse/%s/diag", lowerId);
  snprintf(statusTopic,    sizeof(statusTopic),    "nexforz/polyhouse/%s/status", lowerId);
  snprintf(cmdTopic,       sizeof(cmdTopic),       "nexforz/polyhouse/%s/command", lowerId);
  snprintf(ackTopic,       sizeof(ackTopic),       "nexforz/polyhouse/%s/command/ack", lowerId);

  uint64_t mac = ESP.getEfuseMac();
  snprintf(mqttClientId, sizeof(mqttClientId), "polyhouse-%06lx", (unsigned long)(mac & 0xFFFFFF));

  if (cfg.mqttTls) {
    tlsClient.setCACert(MQTT_ROOT_CA_PEM);
    mqtt.setClient(tlsClient);
  } else {
    mqtt.setClient(plainClient);
  }
  mqtt.setServer(cfg.mqttHost, cfg.mqttPort);
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(15);
  mqtt.setCallback(mqttCallback);

  // Give DHT11 ~1.2 s stabilization from cold power-on
  if (millis() - wakeStartMs < 1200) {
    delay(1200 - (millis() - wakeStartMs));
  }

  if (connectWiFi()) {
#if !ENABLE_DEEP_SLEEP
    dumpConfig(cfg);
    setupOTA();
#endif
    runTelemetryCycle();
  }

#if ENABLE_DEEP_SLEEP
  enterDeepSleep();
#endif
}

void loop() {
  // Reached only when ENABLE_DEEP_SLEEP == 0 (USB debug & OTA mode)
  ArduinoOTA.handle();
  checkFactoryResetButton();
  handleSerialCommands();

  if (WiFi.status() != WL_CONNECTED) {
    unsigned long now = millis();
    if (now - lastWifiRetryMs >= WIFI_RETRY_MS) {
      lastWifiRetryMs = now;
      if (wasWifiUp) rtcWifiReconnects++;
      WiFi.reconnect();
    }
    delay(20);
    return;
  }

  if (!mqtt.connected()) {
    unsigned long now = millis();
    if (now - lastMqttRetryMs >= MQTT_RETRY_MS) {
      lastMqttRetryMs = now;
      ensureMqttConnected();
    }
  } else {
    mqtt.loop();
    if (cmdPending) processPendingCommand();

    unsigned long now = millis();
    if (!firstCycleDone || (now - lastCycleMs >= (unsigned long)cfg.sampleIntervalSec * 1000UL)) {
      firstCycleDone = true;
      lastCycleMs = now;
      runTelemetryCycle();
    }
  }
  delay(20);
}