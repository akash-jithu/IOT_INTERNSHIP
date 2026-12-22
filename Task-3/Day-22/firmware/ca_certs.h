#ifndef CA_CERTS_H
#define CA_CERTS_H

// Paste exported Root CA PEM for careers.nexforz.com before setting NEXFORZ_PLATFORM 1
const char* HTTPS_ROOT_CA_PEM = R"EOF(
-----BEGIN CERTIFICATE-----
REPLACE_WITH_HTTPS_ROOT_CA_PEM
-----END CERTIFICATE-----
)EOF";

// Paste local Mosquitto ca.crt (or production broker Root CA) when mqtt_tls=true in NVS
const char* MQTT_ROOT_CA_PEM = R"EOF(
-----BEGIN CERTIFICATE-----
REPLACE_WITH_BROKER_ROOT_CA_PEM
-----END CERTIFICATE-----
)EOF";

inline bool isPemReady(const char* pem) {
  return pem != nullptr &&
         strstr(pem, "-----BEGIN CERTIFICATE-----") != nullptr &&
         strstr(pem, "REPLACE_WITH_") == nullptr;
}

#endif  // CA_CERTS_H
