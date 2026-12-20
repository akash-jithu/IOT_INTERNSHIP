# Day 7 -- IoT Lab HTTPS Telemetry

## Overview

This document describes the ESP32-based IoT telemetry integration with
the Nexforz IoT Learning Lab. The ESP32 reads temperature and humidity
values from a DHT11 sensor and sends them to the IoT Lab telemetry API
over HTTPS.

## Hardware

-   ESP32-WROOM-32 development board
-   DHT11 temperature and humidity sensor
-   Jumper wires

### Wiring

  DHT11 pin   ESP32 connection
  ----------- ------------------
  VCC         3V3
  DATA        GPIO 4
  GND         GND

## Firmware configuration

The firmware uses the following sensor configuration:

``` cpp
#define DHTPIN 4
#define DHTTYPE DHT11
```

Wi-Fi credentials and the IoT Lab API key are stored locally in
`secrets.h`. Do not commit the real `secrets.h` file or share its
contents. Use a `secrets.h.example` file containing placeholders if a
sample configuration is needed.

## Telemetry API

-   **Method:** `POST`
-   **Endpoint:** `https://careers.nexforz.com/api/iot-lab/v1/telemetry`
-   **Authentication header:** `X-Iot-Lab-Key`
-   **Transport:** HTTPS
-   **Sampling interval:** 60 seconds

The API key is supplied through the `X-Iot-Lab-Key` request header. The
same key is used for the IoT Lab read APIs where applicable.

## Telemetry field mapping

  -----------------------------------------------------------------------
  JSON field              Source                  Description
  ----------------------- ----------------------- -----------------------
  `device_id`             Firmware configuration  Registered IoT Lab
                                                  device identifier

  `temperature_c`         DHT11 temperature       Temperature in degrees
                          reading                 Celsius

  `humidity_pct`          DHT11 humidity reading  Relative humidity
                                                  percentage
  -----------------------------------------------------------------------

Example request body:

``` json
{
  "device_id": "bench-ZEL-RSKR3",
  "temperature_c": 31.8,
  "humidity_pct": 53
}
```

The values above are an example from a successful test, not fixed sensor
values.

## Verification and test results

### Successful telemetry test

The ESP32 connected to Wi-Fi, read the DHT11 sensor, and submitted the
telemetry payload over HTTPS.

Observed result:

``` text
HTTP response: 202
SUCCESS: Telemetry accepted
{"status":"accepted","protocol":"HTTPS","id":3089}
```

The telemetry was also confirmed as visible on the IoT Lab dashboard.

### Invalid API key test

An invalid test key was used to verify that the server rejects
unauthorised telemetry submissions.

Observed result:

``` text
HTTP response: 403
{"message":"Invalid or inactive IoT lab API key."}
```

The server returned HTTP `403` for the invalid or inactive key. Although
the task description may refer to `401`, the observed server response
was `403`.

## Portal

IoT Lab dashboard:

https://careers.nexforz.com/portal/dashboard

Open the IoT Lab dashboard to view the latest temperature and humidity
telemetry for the registered device.

## Security notes

-   Keep the real API key in `secrets.h` only.
-   Ensure `secrets.h` is excluded from version control.
-   Never paste API keys into documentation, screenshots, or public
    repositories.
-   If an API key is exposed, rotate it through the IoT Lab portal.
-   The lab firmware uses `WiFiClientSecure::setInsecure()` for testing.
    This disables certificate verification and is not recommended for
    production deployments. Configure CA certificate validation for
    production use.

## Day 7 outcome

The ESP32 successfully reads temperature and humidity from the DHT11
sensor, sends telemetry to the Nexforz IoT Lab using HTTPS, receives an
HTTP `202` acceptance response, and displays the submitted readings on
the dashboard. An invalid API key was also tested and rejected by the
server with HTTP `403`.
