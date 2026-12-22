# Local Mosquitto TLS (`8883/TCP`) & Per-Device ACL Setup

Reference guide to test `day18_tls_security.ino` (`ACTIVE_TRANSPORT = TRANSPORT_MQTTS`) against a local TLS-enabled Eclipse Mosquitto `2.1.4` broker on Windows (or compare against future `mqtts://careers.nexforz.com:8883`).

## 1. Generate Local Lab CA & Broker Certificate (Git Bash / OpenSSL)

Replace `10.101.179.66` with your laptop's current **Wi-Fi IPv4** from `ipconfig` so the Subject Alternative Name (`SAN`) matches what the ESP32 connects to:

```bash
mkdir -p /c/mosquitto-lab/certs
cd /c/mosquitto-lab/certs

# 1. Lab CA key + self-signed root cert (paste ca.crt into ca_certs.h -> MQTT_ROOT_CA_PEM)
openssl req -x509 -newkey rsa:2048 -nodes -sha256 -days 365 \
  -subj "/CN=Nexforz-Lab-CA" \
  -keyout ca.key -out ca.crt

# 2. Broker key + CSR
openssl req -newkey rsa:2048 -nodes -sha256 \
  -subj "/CN=10.101.179.66" \
  -keyout broker.key -out broker.csr

# 3. SAN extension file (required by modern TLS stacks / mbedTLS)
printf "subjectAltName=IP:10.101.179.66,DNS:localhost\n" > broker.ext

# 4. Sign broker cert with lab CA
openssl x509 -req -sha256 -days 365 \
  -in broker.csr -CA ca.crt -CAkey ca.key -CAcreateserial \
  -extfile broker.ext -out broker.crt
