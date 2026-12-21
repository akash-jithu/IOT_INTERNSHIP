#ifndef PLATFORM_CONFIG_H
#define PLATFORM_CONFIG_H

#include "secrets.h"

// Leave undefined during the current lab cohort (uses local Mosquitto 1883).
// Uncomment only for Run 2 verification or once Nexforz staging/production goes live.
// #define NEXFORZ_PLATFORM

// ---------------------------------------------------------------------------
// Planned Nexforz Platform Placeholders (subject to change — check portal)
// ---------------------------------------------------------------------------
#ifndef NEXFORZ_INSTANCE_URL
  #define NEXFORZ_INSTANCE_URL "https://careers.nexforz.com/api/iot-lab/v1/instance"
#endif

// Note: alternate draft mentioned in brief is /api/v1/iot/telemetry
#ifndef NEXFORZ_HTTP_URL
  #define NEXFORZ_HTTP_URL     "https://careers.nexforz.com/api/iot-lab/v1/telemetry"
#endif

#ifndef NEXFORZ_MQTT_HOST
  #define NEXFORZ_MQTT_HOST    "careers.nexforz.com"
#endif

#ifndef NEXFORZ_MQTT_PORT
  #define NEXFORZ_MQTT_PORT    8883   // MQTTS (TLS required; plain 1883 disabled in prod)
#endif

#ifndef NEXFORZ_COAP_HOST
  #define NEXFORZ_COAP_HOST    "careers.nexforz.com"
#endif

#ifndef NEXFORZ_COAP_PORT
  #define NEXFORZ_COAP_PORT    5684   // CoAPS (DTLS) placeholder for Day 17
#endif

// Safe fallbacks if an older secrets.h lacks the new macros
#ifndef IOT_LAB_API_KEY
  #define IOT_LAB_API_KEY      "nil_PLACEHOLDER_NOT_LIVE"
#endif

#ifndef DEVICE_TOKEN
  #define DEVICE_TOKEN         IOT_LAB_API_KEY
#endif

#ifndef DEVICE_ID
  #define DEVICE_ID            "bench-ZEL-RSKR3"
#endif

// ---------------------------------------------------------------------------
// Local Lab Defaults (active when NEXFORZ_PLATFORM is undefined)
// ---------------------------------------------------------------------------
#ifndef MQTT_BROKER
  #define MQTT_BROKER          "10.101.179.66"
#endif

#ifndef MQTT_PORT
  #define MQTT_PORT            1883
#endif

#ifndef LAB_HTTP_URL
  #define LAB_HTTP_URL         "https://careers.nexforz.com/api/iot-lab/v1/telemetry"
#endif

#ifndef LAB_COAP_HOST
  #define LAB_COAP_HOST        "127.0.0.1"
#endif

#ifndef LAB_COAP_PORT
  #define LAB_COAP_PORT        5683
#endif

// ---------------------------------------------------------------------------
// Compile-Time Active Target Selection
// ---------------------------------------------------------------------------
#ifdef NEXFORZ_PLATFORM
  #define ACTIVE_ENV_NAME      "NEXFORZ_PLATFORM (STAGING/PROD PLACEHOLDER - TLS)"
  #define ACTIVE_HTTP_URL      NEXFORZ_HTTP_URL
  #define ACTIVE_MQTT_HOST     NEXFORZ_MQTT_HOST
  #define ACTIVE_MQTT_PORT     NEXFORZ_MQTT_PORT
  #define ACTIVE_MQTT_TLS      1
  #define ACTIVE_AUTH_TOKEN    DEVICE_TOKEN
  #define ACTIVE_COAP_HOST     NEXFORZ_COAP_HOST
  #define ACTIVE_COAP_PORT     NEXFORZ_COAP_PORT
#else
  #define ACTIVE_ENV_NAME      "LOCAL_MOSQUITTO_LAB (PLAINTEXT TCP 1883)"
  #define ACTIVE_HTTP_URL      LAB_HTTP_URL
  #define ACTIVE_MQTT_HOST     MQTT_BROKER
  #define ACTIVE_MQTT_PORT     MQTT_PORT
  #define ACTIVE_MQTT_TLS      0
  #define ACTIVE_AUTH_TOKEN    IOT_LAB_API_KEY
  #define ACTIVE_COAP_HOST     LAB_COAP_HOST
  #define ACTIVE_COAP_PORT     LAB_COAP_PORT
#endif

#endif  // PLATFORM_CONFIG_H