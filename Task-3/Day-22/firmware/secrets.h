#ifndef SECRETS_H
#define SECRETS_H

// Nexforz IoT Lab HTTPS fallback key (careers.nexforz.com -> IoT Lab)
#define IOT_LAB_URL      "https://careers.nexforz.com/api/iot-lab/v1/telemetry"
#define IOT_LAB_API_KEY  "nil_YOUR_API_KEY_HERE"

// Fail-closed ArduinoOTA password (12+ chars; active only when ENABLE_DEEP_SLEEP == 0)
#define OTA_PASSWORD     "CHANGE_ME_OTA_PASSWORD"

#endif  // SECRETS_H
