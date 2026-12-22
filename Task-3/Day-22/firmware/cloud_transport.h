#ifndef CLOUD_TRANSPORT_H
#define CLOUD_TRANSPORT_H

#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include "ca_certs.h"

class CloudTransport {
 public:
  virtual ~CloudTransport() {}
  virtual bool publishTelemetry(const char* json, size_t len) = 0;
  virtual const char* name() const = 0;
};

class IotLabMqttTransport : public CloudTransport {
 public:
  IotLabMqttTransport(PubSubClient& client, const char* topic)
      : mqtt_(client), topic_(topic) {}

  bool publishTelemetry(const char* json, size_t len) override {
    if (!mqtt_.connected()) return false;
    // Explicit uint8_t* + retained=false prevents PubSubClient overload ambiguity
    return mqtt_.publish(topic_, reinterpret_cast<const uint8_t*>(json), len, false);
  }

  const char* name() const override { return "IotLabMqttTransport"; }

 private:
  PubSubClient& mqtt_;
  const char*   topic_;
};

class IotLabHttpsTransport : public CloudTransport {
 public:
  IotLabHttpsTransport(const char* url, const char* apiKey, const char* rootCaPem)
      : url_(url), apiKey_(apiKey), rootCaPem_(rootCaPem) {}

  bool publishTelemetry(const char* json, size_t len) override {
    if (!isPemReady(rootCaPem_)) {
      Serial.println("[HTTPS] BLOCKED: Paste Root CA PEM in ca_certs.h (fail-closed)");
      return false;
    }
    if (apiKey_ == nullptr || strstr(apiKey_, "YOUR_API_KEY") != nullptr) {
      Serial.println("[HTTPS] BLOCKED: Set IOT_LAB_API_KEY in secrets.h");
      return false;
    }

    WiFiClientSecure tls;
    tls.setCACert(rootCaPem_);

    HTTPClient http;
    http.setTimeout(8000);
    if (!http.begin(tls, url_)) {
      Serial.println("[HTTPS] http.begin() failed");
      return false;
    }

    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-Iot-Lab-Key", apiKey_);

    unsigned long t0 = millis();
    int code = http.POST(reinterpret_cast<uint8_t*>(const_cast<char*>(json)), len);
    unsigned long ms = millis() - t0;
    String body = http.getString();
    http.end();

    Serial.printf("[HTTPS] HTTP %d | %lu ms | %u B | heap=%u | body=%s\n",
                  code, ms, (unsigned)len, ESP.getFreeHeap(), body.c_str());
    return (code == 200 || code == 202);
  }

  const char* name() const override { return "IotLabHttpsTransport"; }

 private:
  const char* url_;
  const char* apiKey_;
  const char* rootCaPem_;
};

#endif  // CLOUD_TRANSPORT_H