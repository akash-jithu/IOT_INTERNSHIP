#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <time.h>
#include <math.h>
#include <string.h>
#include <ctype.h>
#include "config_manager.h"
#include "ca_certs.h"

// Hardware (bench-ZEL-RSKR3)
#define DHTPIN            27
#define DHTTYPE           DHT11
#define FACTORY_RESET_PIN 0       // Onboard BOOT button (active LOW, zero extra wiring)

const char*         FW_VERSION             = "0.19.0";
const int           TELEMETRY_SCHEMA_VER   = 1;
const unsigned long RESET_HOLD_MS          = 5000;
const unsigned long WIFI_RETRY_MS          = 10000;
const unsigned long MQTT_RETRY_MS          = 5000;
const char*         AP_PASSPHRASE          = "nexforz-setup";  // WPA2-PSK (13 chars)

DHT              dht(DHTPIN, DHTTYPE);
NodeConfig       cfg;
WiFiClient       plainClient;
WiFiClientSecure tlsClient;
PubSubClient     mqtt;
WebServer        portalServer(80);
DNSServer        dnsServer;

bool          provisioningMode = false;
bool          mqttConfigured   = false;
bool          firstPubSent     = false;
unsigned long lastPubMs        = 0;
unsigned long lastWifiRetryMs  = 0;
unsigned long lastMqttRetryMs  = 0;

// Factory reset button hold tracking
bool          btnWasDown   = false;
unsigned long btnDownMs    = 0;
int           lastHoldSec  = 0;

// MQTT topics & client ID (built from NVS cfg.nodeId)
char mqttClientId[32];
char telemetryTopic[96];
char statusTopic[96];
char cmdTopic[96];
char ackTopic[96];
char payloadBuf[512];

// Non-blocking MQTT command queue + 16-slot idempotency buffer (Day 13 pattern)
volatile bool cmdPending = false;
char          cmdRawBuf[256];
char          seenCmdIds[16][32];
size_t        seenCmdIdx = 0;

// USB serial command buffer
char   serialBuf[512];
size_t serialLen = 0;

bool isValidPemConfigured(const char* pem) {
  return pem != nullptr &&
         strstr(pem, "-----BEGIN CERTIFICATE-----") != nullptr &&
         strstr(pem, "REPLACE_WITH_") == nullptr;
}

void buildLowercaseId(const char* src, char* dst, size_t dstSize) {
  size_t i = 0;
  for (; src[i] != '\0' && i < dstSize - 1; i++) {
    dst[i] = (char)tolower((unsigned char)src[i]);
  }
  dst[i] = '\0';
}

String htmlEscape(const char* s) {
  String out;
  for (size_t i = 0; s[i] != '\0'; i++) {
    if (s[i] == '&') out += "&amp;";
    else if (s[i] == '<') out += "&lt;";
    else if (s[i] == '>') out += "&gt;";
    else if (s[i] == '"') out += "&quot;";
    else out += s[i];
  }
  return out;
}

void factoryResetAndRestart() {
  Serial.println("\n[RESET] 5 s hold confirmed — clearing NVS & restarting into AP provisioning...");
  factoryResetNvs();
  delay(400);
  ESP.restart();
}

// Press & hold BOOT (GPIO 0) for 5 s while running (do NOT hold during power-on/EN)
void checkFactoryResetButton() {
  bool isDown = (digitalRead(FACTORY_RESET_PIN) == LOW);
  if (isDown) {
    if (!btnWasDown) {
      btnWasDown  = true;
      btnDownMs   = millis();
      lastHoldSec = 0;
      Serial.println("[RESET] BOOT held — keep holding 5 s to factory reset NVS");
    }
    unsigned long held = millis() - btnDownMs;
    int sec = (int)(held / 1000UL);
    if (sec > lastHoldSec && sec < 5) {
      lastHoldSec = sec;
      Serial.printf("[RESET] Holding... %d/5 s\n", sec);
    }
    if (held >= RESET_HOLD_MS) {
      factoryResetAndRestart();
    }
  } else if (btnWasDown) {
    btnWasDown = false;
    Serial.println("[RESET] Released before 5 s — cancelled");
  }
}

// ---------------------------------------------------------------------------
// Captive-portal AP provisioning mode (blank node / after factory reset)
// ---------------------------------------------------------------------------
void handleCaptiveRedirect() {
  portalServer.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
  portalServer.send(302, "text/plain", "");
}

void handlePortalRoot() {
  String page =
      "<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
      "<title>Nexforz Node Setup</title>"
      "<style>body{font-family:sans-serif;max-width:420px;margin:20px auto;padding:0 12px}"
      "label{display:block;margin-top:10px;font-weight:bold}input{width:100%;padding:6px;box-sizing:border-box}"
      "button{margin-top:16px;width:100%;padding:10px;font-size:16px}</style></head><body>"
      "<h2>Nexforz Edge Node Provisioning</h2>"
      "<p>Config schema v" + String(CONFIG_SCHEMA_VERSION) + " (writes NVS <code>polyhouse</code>)</p>"
      "<form method='POST' action='/save'>"
      "<label>Wi-Fi SSID</label><input name='wifi_ssid' required value='" + htmlEscape(cfg.wifiSsid) + "'>"
      "<label>Wi-Fi Password</label><input name='wifi_pass' type='password' placeholder='leave blank to keep current'>"
      "<label>Node ID</label><input name='node_id' required value='" + htmlEscape(cfg.nodeId) + "'>"
      "<label>MQTT Broker Host</label><input name='mqtt_host' required value='" + htmlEscape(cfg.mqttHost) + "'>"
      "<label>MQTT Port</label><input name='mqtt_port' type='number' min='1' max='65535' value='" + String(cfg.mqttPort) + "'>"
      "<label><input style='width:auto' name='mqtt_tls' type='checkbox' value='1'" + (cfg.mqttTls ? " checked" : "") + "> Use TLS (8883, requires ca_certs.h)</label>"
      "<label>MQTT User (optional)</label><input name='mqtt_user' value='" + htmlEscape(cfg.mqttUser) + "'>"
      "<label>MQTT Password (optional)</label><input name='mqtt_pass' type='password' placeholder='leave blank to keep current'>"
      "<label>Sample Interval (30-3600 s)</label><input name='sample_interval_s' type='number' min='30' max='3600' value='" + String(cfg.sampleIntervalSec) + "'>"
      "<label>Temp Offset (C)</label><input name='temp_offset_c' type='number' step='0.1' value='" + String(cfg.tempOffsetC, 1) + "'>"
      "<label>Humidity Offset (%)</label><input name='hum_offset_pct' type='number' step='0.1' value='" + String(cfg.humOffsetPct, 1) + "'>"
      "<label>CO2 Offset (ppm, v2)</label><input name='co2_offset_ppm' type='number' step='1' value='" + String(cfg.co2OffsetPpm, 0) + "'>"
      "<button type='submit'>Save to NVS &amp; Reboot</button></form></body></html>";
  portalServer.send(200, "text/html", page);
}

void handlePortalSave() {
  String ssid = portalServer.arg("wifi_ssid");
  ssid.trim();
  if (ssid.length() == 0) {
    portalServer.send(400, "text/plain", "wifi_ssid is required");
    return;
  }

  copyStr(cfg.wifiSsid, sizeof(cfg.wifiSsid), ssid.c_str());
  if (portalServer.arg("wifi_pass").length() > 0) {
    copyStr(cfg.wifiPass, sizeof(cfg.wifiPass), portalServer.arg("wifi_pass").c_str());
  }
  if (portalServer.arg("node_id").length() > 0) {
    copyStr(cfg.nodeId, sizeof(cfg.nodeId), portalServer.arg("node_id").c_str());
  }
  if (portalServer.arg("mqtt_host").length() > 0) {
    copyStr(cfg.mqttHost, sizeof(cfg.mqttHost), portalServer.arg("mqtt_host").c_str());
  }
  int port = portalServer.arg("mqtt_port").toInt();
  if (port >= 1 && port <= 65535) {
    cfg.mqttPort = (uint16_t)port;
  }
  cfg.mqttTls = portalServer.hasArg("mqtt_tls");
  copyStr(cfg.mqttUser, sizeof(cfg.mqttUser), portalServer.arg("mqtt_user").c_str());
  if (portalServer.arg("mqtt_pass").length() > 0) {
    copyStr(cfg.mqttPass, sizeof(cfg.mqttPass), portalServer.arg("mqtt_pass").c_str());
  }
  int iv = portalServer.arg("sample_interval_s").toInt();
  if (iv < MIN_INTERVAL_SEC || iv > MAX_INTERVAL_SEC) {
    iv = DEFAULT_INTERVAL_SEC;
  }
  cfg.sampleIntervalSec = (uint32_t)iv;
  cfg.tempOffsetC       = portalServer.arg("temp_offset_c").toFloat();
  cfg.humOffsetPct      = portalServer.arg("hum_offset_pct").toFloat();
  cfg.co2OffsetPpm      = portalServer.arg("co2_offset_ppm").toFloat();
  cfg.configVersion     = CONFIG_SCHEMA_VERSION;

  saveConfig(cfg);
  portalServer.send(200, "text/html",
                    "<!doctype html><html><body style='font-family:sans-serif;text-align:center;margin-top:40px'>"
                    "<h2>Saved to NVS</h2><p>Rebooting into STA mode...</p></body></html>");
  delay(1500);
  ESP.restart();
}

void startProvisioningMode() {
  provisioningMode = true;
  uint64_t mac = ESP.getEfuseMac();
  char apSsid[32];
  snprintf(apSsid, sizeof(apSsid), "Nexforz-Setup-%06lx", (unsigned long)(mac & 0xFFFFFF));

  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSsid, AP_PASSPHRASE);
  delay(200);
  IPAddress apIp = WiFi.softAPIP();

  dnsServer.start(53, "*", apIp);
  portalServer.on("/", HTTP_GET, handlePortalRoot);
  portalServer.on("/save", HTTP_POST, handlePortalSave);
  portalServer.onNotFound(handleCaptiveRedirect);
  portalServer.begin();

  Serial.println("\n================ PROVISIONING MODE ================");
  Serial.printf("AP SSID    : %s\n", apSsid);
  Serial.printf("AP Pass    : %s (lab setup AP)\n", AP_PASSPHRASE);
  Serial.printf("Portal URL : http://%s/\n", apIp.toString().c_str());
  Serial.println("Or send: import_config {\"wifi_ssid\":\"...\",\"wifi_pass\":\"...\"}");
  Serial.println("===================================================");
}

// ---------------------------------------------------------------------------
// Wi-Fi, NTP & MQTT
// ---------------------------------------------------------------------------
void initTopics() {
  char lowerId[40];
  buildLowercaseId(cfg.nodeId, lowerId, sizeof(lowerId));
  snprintf(telemetryTopic, sizeof(telemetryTopic), "nexforz/polyhouse/%s/telemetry", lowerId);
  snprintf(statusTopic,    sizeof(statusTopic),    "nexforz/polyhouse/%s/status", lowerId);
  snprintf(cmdTopic,       sizeof(cmdTopic),       "nexforz/polyhouse/%s/command", lowerId);
  snprintf(ackTopic,       sizeof(ackTopic),       "nexforz/polyhouse/%s/command/ack", lowerId);

  uint64_t mac = ESP.getEfuseMac();
  snprintf(mqttClientId, sizeof(mqttClientId), "polyhouse-%06lx", (unsigned long)(mac & 0xFFFFFF));
}

bool connectWiFiFromConfig() {
  WiFi.mode(WIFI_STA);
  Serial.printf("Connecting WiFi SSID='%s'...", cfg.wifiSsid);
  WiFi.begin(cfg.wifiSsid, cfg.wifiPass);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    checkFactoryResetButton();
    delay(250);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\nWiFi connected | IP=%s | RSSI=%d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    return true;
  }
  Serial.println("\nWiFi connect timed out (will retry in loop; hold BOOT 5 s or use import_config)");
  return false;
}

bool syncNTP(int maxTries = 10) {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  Serial.print("Syncing NTP...");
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

bool isDuplicateCmdId(const char* id) {
  for (size_t i = 0; i < 16; i++) {
    if (seenCmdIds[i][0] != '\0' && strcmp(seenCmdIds[i], id) == 0) {
      return true;
    }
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
  doc["config_version"]    = cfg.configVersion;

  char out[320];
  size_t n = serializeJson(doc, out, sizeof(out));
  if (n > 0 && n < sizeof(out)) {
    mqtt.publish(ackTopic, out, n);
    Serial.printf("[ACK] %s\n", out);
  }
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  (void)topic;
  if (cmdPending) {
    return;
  }
  size_t n = (length < sizeof(cmdRawBuf) - 1) ? length : sizeof(cmdRawBuf) - 1;
  memcpy(cmdRawBuf, payload, n);
  cmdRawBuf[n] = '\0';
  cmdPending   = true;
}

void processPendingCommand() {
  cmdPending = false;
  Serial.printf("\n[CMD] Received: %s\n", cmdRawBuf);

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

  if (strcmp(cmd, "set_interval") == 0) {
    if (!doc["value"].is<int>()) {
      publishAck(cmdId, cmd, "rejected", "missing integer value", false);
      return;
    }
    int newSec = doc["value"].as<int>();
    if (newSec < MIN_INTERVAL_SEC || newSec > MAX_INTERVAL_SEC) {
      publishAck(cmdId, cmd, "rejected", "value must be 30..3600", false);
      return;
    }
    if (saveSampleInterval((uint32_t)newSec)) {
      cfg.sampleIntervalSec = (uint32_t)newSec;
      publishAck(cmdId, cmd, "ok", "interval updated and persisted to NVS", true);
    } else {
      publishAck(cmdId, cmd, "error", "NVS write failed", false);
    }
  } else if (strcmp(cmd, "get_status") == 0) {
    char detail[96];
    snprintf(detail, sizeof(detail), "uptime=%lus rssi=%ddBm cfg_v=%lu interval=%lus",
             millis() / 1000UL, WiFi.RSSI(),
             (unsigned long)cfg.configVersion, (unsigned long)cfg.sampleIntervalSec);
    publishAck(cmdId, cmd, "ok", detail, false);
  } else {
    publishAck(cmdId, cmd, "rejected", "command not whitelisted", false);
  }
}

void setupMqttClient() {
  if (cfg.mqttTls) {
    if (!isValidPemConfigured(MQTT_ROOT_CA_PEM)) {
      Serial.println("[MQTT TLS] BLOCKED: Paste broker CA PEM into ca_certs.h (fail-closed)");
      mqttConfigured = false;
      return;
    }
    tlsClient.setCACert(MQTT_ROOT_CA_PEM);
    mqtt.setClient(tlsClient);
  } else {
    mqtt.setClient(plainClient);
  }
  mqtt.setServer(cfg.mqttHost, cfg.mqttPort);
  mqtt.setBufferSize(512);
  mqtt.setCallback(mqttCallback);
  mqttConfigured = true;
}

bool ensureMqttConnected() {
  if (!mqttConfigured) {
    return false;
  }
  if (mqtt.connected()) {
    return true;
  }
  unsigned long now = millis();
  if (now - lastMqttRetryMs < MQTT_RETRY_MS) {
    return false;
  }
  lastMqttRetryMs = now;

  const char* user = (cfg.mqttUser[0] != '\0') ? cfg.mqttUser : nullptr;
  const char* pass = (user != nullptr && cfg.mqttPass[0] != '\0') ? cfg.mqttPass : nullptr;

  Serial.printf("[MQTT] Connecting %s://%s:%u as %s...",
                cfg.mqttTls ? "tls" : "tcp", cfg.mqttHost, (unsigned)cfg.mqttPort, mqttClientId);
  if (mqtt.connect(mqttClientId, user, pass, statusTopic, 1, true, "offline")) {
    Serial.println(" CONNECTED");
    mqtt.publish(statusTopic, "online", true);
    mqtt.subscribe(cmdTopic, 1);
    Serial.printf("[MQTT] Subscribed (QoS 1): %s\n", cmdTopic);
    return true;
  }
  Serial.printf(" FAILED rc=%d\n", mqtt.state());
  return false;
}

void publishTelemetry() {
  char ts[25];
  bool timeValid = getIsoTime(ts, sizeof(ts));
  if (!timeValid && WiFi.status() == WL_CONNECTED && syncNTP(3)) {
    timeValid = getIsoTime(ts, sizeof(ts));
  }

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

  if (!timeValid || !sensorValid) {
    Serial.printf("SKIPPED: time_valid=%s sensor_valid=%s\n",
                  timeValid ? "true" : "false", sensorValid ? "true" : "false");
    return;
  }

  JsonDocument doc;
  doc["schema_version"] = TELEMETRY_SCHEMA_VER;
  doc["node_id"]        = cfg.nodeId;
  doc["ts"]             = ts;
  doc["fw_version"]     = FW_VERSION;
  JsonObject sensors    = doc["sensors"].to<JsonObject>();
  sensors["temp_c"]       = roundf(temp * 10.0f) / 10.0f;
  sensors["humidity_pct"] = roundf(hum * 10.0f) / 10.0f;
  doc["time_valid"]     = timeValid;
  doc["sensor_valid"]   = sensorValid;

  if (doc.overflowed()) {
    return;
  }
  size_t len = serializeJson(doc, payloadBuf, sizeof(payloadBuf));
  if (len == 0 || len >= sizeof(payloadBuf)) {
    return;
  }
  bool ok = mqtt.publish(telemetryTopic, payloadBuf, len);
  Serial.printf("[PUB] %s (%u B, interval=%lus): %s\n",
                ok ? "OK" : "FAILED", (unsigned)len,
                (unsigned long)cfg.sampleIntervalSec, payloadBuf);
}

// ---------------------------------------------------------------------------
// USB serial commands (115200 baud, New Line)
// ---------------------------------------------------------------------------
void handleSerialLine(char* line) {
  while (*line == ' ') line++;
  if (*line == '\0') return;

  if (strcasecmp(line, "dump_config") == 0) {
    dumpConfig(cfg);
  } else if (strcasecmp(line, "factory_reset") == 0) {
    factoryResetAndRestart();
  } else if (strcasecmp(line, "reboot") == 0) {
    Serial.println("[SYS] Rebooting...");
    delay(200);
    ESP.restart();
  } else if (strncasecmp(line, "import_config ", 14) == 0) {
    const char* err = nullptr;
    if (importConfigJson(cfg, line + 14, err)) {
      Serial.println("[CFG] import_config OK — run 'reboot' to apply Wi-Fi/MQTT/node_id changes");
      dumpConfig(cfg);
    } else {
      Serial.printf("[CFG] import_config FAILED: %s\n", err ? err : "unknown error");
    }
  } else {
    Serial.println("Commands: dump_config | import_config <json> | factory_reset | reboot");
  }
}

void handleSerialCommands() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      serialBuf[serialLen] = '\0';
      handleSerialLine(serialBuf);
      serialLen = 0;
    } else if (serialLen < sizeof(serialBuf) - 1) {
      serialBuf[serialLen++] = c;
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(2500);

  pinMode(FACTORY_RESET_PIN, INPUT_PULLUP);
  dht.begin();
  delay(1000);

  Serial.println("\nNexforz Day 19 - NVS Edge Node Configuration Manager");
  Serial.printf("FW Version : %s | Config Schema v%d\n", FW_VERSION, CONFIG_SCHEMA_VERSION);
  Serial.println("Serial Cmd : dump_config | import_config <json> | factory_reset | reboot");
  Serial.println("Reset Pin  : Hold BOOT (GPIO 0) for 5 s while running");

  if (!loadConfig(cfg)) {
    startProvisioningMode();
    return;
  }

  initTopics();
  dumpConfig(cfg);
  connectWiFiFromConfig();
  if (WiFi.status() == WL_CONNECTED) {
    syncNTP();
  }
  setupMqttClient();
}

void loop() {
  checkFactoryResetButton();
  handleSerialCommands();

  if (provisioningMode) {
    dnsServer.processNextRequest();
    portalServer.handleClient();
    delay(10);
    return;
  }

  if (WiFi.status() != WL_CONNECTED) {
    unsigned long now = millis();
    if (now - lastWifiRetryMs >= WIFI_RETRY_MS) {
      lastWifiRetryMs = now;
      Serial.println("WiFi disconnected; reconnecting...");
      WiFi.reconnect();
    }
    delay(20);
    return;
  }

  if (ensureMqttConnected()) {
    mqtt.loop();
    if (cmdPending) {
      processPendingCommand();
    }
    unsigned long now = millis();
    if (!firstPubSent || (now - lastPubMs >= (unsigned long)cfg.sampleIntervalSec * 1000UL)) {
      firstPubSent = true;
      lastPubMs = now;
      publishTelemetry();
    }
  }

  delay(20);
}