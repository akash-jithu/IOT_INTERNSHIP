#include <Arduino.h>
#include <string.h>
#include "platform_config.h"
#include "cloud_transport.h"

// Sample SensorBundle v1 payload (matches Day 8 / 12-13 schema)
const char* SAMPLE_BUNDLE_JSON =
    "{\"schema_version\":1,\"node_id\":\"bench-ZEL-RSKR3\","
    "\"ts\":\"2026-12-21T14:00:00Z\",\"fw_version\":\"0.15.0\","
    "\"sensors\":{\"temp_c\":30.2,\"humidity_pct\":64.0},"
    "\"time_valid\":true,\"sensor_valid\":true}";

const char* MQTT_TELEMETRY_TOPIC = "nexforz/polyhouse/bench-zel-rskr3/telemetry";
const char* COAP_RESOURCE_PATH = "/v1/t";

IotLabHttpsTransport httpsTransport(
    ACTIVE_HTTP_URL,
    NEXFORZ_INSTANCE_URL,
    ACTIVE_AUTH_TOKEN);

IotLabMqttTransport mqttTransport(
    ACTIVE_MQTT_HOST,
    ACTIVE_MQTT_PORT,
    (ACTIVE_MQTT_TLS != 0),
    "polyhouse-094d3c",
    ACTIVE_AUTH_TOKEN);

IotLabCoapTransport coapTransport(
    ACTIVE_COAP_HOST,
    ACTIVE_COAP_PORT,
    (ACTIVE_MQTT_TLS != 0));

CloudTransport* transports[3] = {
    &httpsTransport,
    &mqttTransport,
    &coapTransport
};

const char* targetPaths[3] = {
    ACTIVE_HTTP_URL,
    MQTT_TELEMETRY_TOPIC,
    COAP_RESOURCE_PATH
};

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\nNexforz Day 15 - Platform Preview & CloudTransport Stub");
  Serial.print("Active Environment : ");
  Serial.println(ACTIVE_ENV_NAME);

  size_t payloadLen = strlen(SAMPLE_BUNDLE_JSON);
  Serial.print("Sample Payload Len : ");
  Serial.print((unsigned)payloadLen);
  Serial.println(" / 512 bytes");

  for (size_t i = 0; i < 3; i++) {
    Serial.printf("\n--- Testing %s ---\n", transports[i]->name());
    if (transports[i]->begin()) {
      transports[i]->discoverInstance();
      bool ok = transports[i]->publishTelemetry(
          targetPaths[i], SAMPLE_BUNDLE_JSON, payloadLen);
      Serial.printf("Stub publish result: %s\n", ok ? "OK" : "FAILED");
    }
  }
}

void loop() {
  for (size_t i = 0; i < 3; i++) {
    transports[i]->loop();
  }
  delay(1000);
}