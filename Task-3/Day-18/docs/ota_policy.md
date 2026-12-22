# OTA Security Policy (`bench-ZEL-RSKR3`)

## Current Lab Control: Password-Protected `ArduinoOTA`

- `day18_tls_security.ino` enforces a **fail-closed password check** before calling `ArduinoOTA.begin()`:
  - If `OTA_PASSWORD` is empty, shorter than **8 characters**, or left at `"CHANGE_ME_OTA_PASSWORD"`, OTA stays **disabled** at runtime.
  - Use a unique **12+ character** password stored only in local Git-ignored `secrets.h`.
  - OTA runs only on the trusted lab/maintenance subnet (`DEVICE_ID.local`).

## Unsigned Firmware Risk (Why Passworded `ArduinoOTA` Is Lab-Only)

`ArduinoOTA` protects initiation using an **MD5 challenge-response password check**, **not** cryptographic code signing or TLS transport encryption:

1. **No authenticity proof (unsigned binary):** If an attacker learns or guesses `OTA_PASSWORD` (or intercepts the LAN update stream), the ESP32 will flash any valid ESP32 binary image without verifying a trusted vendor signature.
2. **No confidentiality / tamper detection in transit:** Firmware chunks travel unencrypted over the LAN TCP socket, exposing firmware logic and hardcoded configs to sniffing or modification during transfer.
3. **No rollback protection:** An attacker could downgrade a node to an older firmware build containing known bugs or weaker TLS settings.
4. **MD5 weakness & flash exposure:** Challenge-response MD5 is far weaker than modern asymmetric signatures; without ESP32 Flash Encryption, an attacker with physical access can still dump flash directly.

## Production Migration Target (Aligns with Day 6 OTA Policy)

Before deploying field polyhouse nodes unattended:

1. **Signed OTA images:** Enable **ESP32 Secure Boot v2** (RSA-3072 or ECDSA signing key kept offline in CI/vault) so the bootloader rejects unsigned or modified images.
2. **HTTPS pull OTA only:** Replace push-based `ArduinoOTA` with device-initiated **HTTPS OTA** over TLS (`setCACert()`) pulling versioned images from a Nexforz-controlled artifact server.
3. **Version & rollback checks:** Enforce monotonic firmware version checks and automatic rollback (`esp_ota_mark_app_valid_cancel_rollback()`) if post-update Wi-Fi/TLS health checks fail.
4. **Flash encryption:** Enable ESP32 Flash Encryption on production hardware to protect credentials at rest against physical extraction.
