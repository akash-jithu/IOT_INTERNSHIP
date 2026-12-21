#ifndef CLOUD_TRANSPORT_H
#define CLOUD_TRANSPORT_H

#include <Arduino.h>
#include <string.h>
#include "platform_config.h"

// Abstract transport contract so application code stays independent of HTTP/MQTT/CoAP
class CloudTransport {
public:
  virtual ~CloudTransport() = default;

  virtual const char* name() const = 0;
  virtual bool begin() = 0;
  virtual bool isConnected() const = 0;
  virtual bool discoverInstance() { return false; }
  virtual bool publishTelemetry(const char* topicOrPath,
                                const char* jsonPayload,
                                size_t payloadLen) = 0;
  virtual void loop() {}
  virtual void end() {}
};

// ---------------------------------------------------------------------------
// HTTPS REST Transport Stub (wires to Day 7-9 WiFiClientSecure + HTTPClient)
// ---------------------------------------------------------------------------
class IotLabHttpsTransport : public CloudTransport {
public:
  IotLabHttpsTransport(const char* telemetryUrl,
                       const char* instanceUrl,
                       const char* authToken)
      : _telemetryUrl(telemetryUrl),
        _instanceUrl(instanceUrl),
        _authToken(authToken),
        _initialized(false) {}

  const char* name() const override { return "IotLabHttpsTransport"; }

  bool begin() override {
    _initialized = (_telemetryUrl != nullptr && _telemetryUrl[0] != '\0');
    Serial.printf("[HTTPS STUB] begin() url=%s token_len=%u\n",
                  _telemetryUrl ? _telemetryUrl : "(null)",
                  _authToken ? (unsigned)strlen(_authToken) : 0U);
    return _initialized;
  }

  bool isConnected() const override { return _initialized; }

  bool discoverInstance() override {
    // Future: GET _instanceUrl and parse dynamic telemetry/MQTT/CoAP endpoints
    Serial.printf("[HTTPS STUB] discoverInstance() GET %s (not live call in stub)\n",
                  _instanceUrl ? _instanceUrl : "(null)");
    return true;
  }

  bool publishTelemetry(const char* /*topicOrPath*/,
                        const char* jsonPayload,
                        size_t payloadLen) override {
    if (!_initialized || jsonPayload == nullptr || payloadLen == 0 || payloadLen >= 512) {
      return false;
    }
    // Never log raw API keys or tokens
    Serial.printf("[HTTPS STUB] POST %s | Header: X-Iot-Lab-Key: <redacted> | %u B\n",
                  _telemetryUrl, (unsigned)payloadLen);
    return true;
  }

  void end() override { _initialized = false; }

private:
  const char* _telemetryUrl;
  const char* _instanceUrl;
  const char* _authToken;
  bool _initialized;
};

// ---------------------------------------------------------------------------
// MQTT / MQTTS Transport Stub (wires to Day 12-13 PubSubClient + Day 18 TLS)
// ---------------------------------------------------------------------------
class IotLabMqttTransport : public CloudTransport {
public:
  IotLabMqttTransport(const char* host,
                      uint16_t port,
                      bool useTls,
                      const char* clientId,
                      const char* authToken)
      : _host(host),
        _port(port),
        _useTls(useTls),
        _clientId(clientId),
        _authToken(authToken),
        _connected(false) {}

  const char* name() const override { return "IotLabMqttTransport"; }

  bool begin() override {
    _connected = (_host != nullptr && _host[0] != '\0' && _port > 0);
    Serial.printf("[MQTT STUB] begin() %s://%s:%u client_id=%s token_len=%u\n",
                  _useTls ? "mqtts" : "mqtt",
                  _host ? _host : "(null)",
                  (unsigned)_port,
                  _clientId ? _clientId : "(null)",
                  _authToken ? (unsigned)strlen(_authToken) : 0U);
    return _connected;
  }

  bool isConnected() const override { return _connected; }

  bool publishTelemetry(const char* topicOrPath,
                        const char* jsonPayload,
                        size_t payloadLen) override {
    if (!_connected || topicOrPath == nullptr || jsonPayload == nullptr ||
        payloadLen == 0 || payloadLen >= 512) {
      return false;
    }
    // Future: attach WiFiClientSecure + CA cert when _useTls == true
    Serial.printf("[MQTT STUB] PUBLISH (%s) topic=%s | %u B\n",
                  _useTls ? "TLS" : "TCP",
                  topicOrPath,
                  (unsigned)payloadLen);
    return true;
  }

  void loop() override {
    // Future: call mqtt.loop() and process pending Day 13 command buffer
  }

  void end() override { _connected = false; }

private:
  const char* _host;
  uint16_t _port;
  bool _useTls;
  const char* _clientId;
  const char* _authToken;
  bool _connected;
};

// ---------------------------------------------------------------------------
// CoAP / CoAPS UDP Transport Stub (Day 17 sleepy-node implementation target)
// ---------------------------------------------------------------------------
class IotLabCoapTransport : public CloudTransport {
public:
  IotLabCoapTransport(const char* host, uint16_t port, bool useDtls)
      : _host(host),
        _port(port),
        _useDtls(useDtls),
        _initialized(false) {}

  const char* name() const override { return "IotLabCoapTransport"; }

  bool begin() override {
    _initialized = (_host != nullptr && _host[0] != '\0' && _port > 0);
    Serial.printf("[COAP STUB] begin() %s://%s:%u (Day 17 UDP placeholder)\n",
                  _useDtls ? "coaps" : "coap",
                  _host ? _host : "(null)",
                  (unsigned)_port);
    return _initialized;
  }

  bool isConnected() const override { return _initialized; }

  bool publishTelemetry(const char* topicOrPath,
                        const char* jsonPayload,
                        size_t payloadLen) override {
    if (!_initialized || jsonPayload == nullptr || payloadLen == 0 || payloadLen >= 512) {
      return false;
    }
    Serial.printf("[COAP STUB] NON POST %s://%s:%u%s | %u B\n",
                  _useDtls ? "coaps" : "coap",
                  _host,
                  (unsigned)_port,
                  topicOrPath ? topicOrPath : "/v1/t",
                  (unsigned)payloadLen);
    return true;
  }

  void end() override { _initialized = false; }

private:
  const char* _host;
  uint16_t _port;
  bool _useDtls;
  bool _initialized;
};

#endif  // CLOUD_TRANSPORT_H