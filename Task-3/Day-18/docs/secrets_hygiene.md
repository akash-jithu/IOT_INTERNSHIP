# Intern-Safe Secrets Hygiene & Wi-Fi Security Checklist

## Rules for `secrets.h` & Version Control

- [ ] **Never commit `secrets.h`:** Verify `.gitignore` lists `secrets.h` before initializing or pushing a repo; check `git status` and staged diffs before every commit.
- [ ] **Maintain templates only:** Commit `firmware/secrets.example.h` with clearly fake placeholders (`nil_YOUR_API_KEY_HERE`, `CHANGE_ME_OTA_PASSWORD`).
- [ ] **Separate credentials per node:** Assign unique `DEVICE_TOKEN` / `MQTT_USER` + `MQTT_PASS` values per physical ESP32 so one compromised board affects only its own topic subtree.
- [ ] **No raw secrets in logs or screenshots:** Print `token_len` instead of keys over Serial; switch away from the `secrets.h` tab before taking IDE screenshots.
- [ ] **Use strong passwords:** Minimum 12 characters for `OTA_PASSWORD` and per-node MQTT passwords; never reuse Wi-Fi or personal passwords.

## Leak & Rotation Procedure

If an API key, MQTT password, or Wi-Fi password is accidentally committed, pasted into chat, or exposed on a screen:

1. **Revoke/regenerate immediately** in `careers.nexforz.com` (for `IOT_LAB_API_KEY` / `DEVICE_TOKEN`) and regenerate the node's entry in the Mosquitto password file.
2. **Rotate affected credentials** (`OTA_PASSWORD` and `WIFI_PASSWORD` if LAN access was exposed).
3. **Update local `secrets.h` and re-flash** the ESP32 (`bench-ZEL-RSKR3`), confirming the new credential returns HTTP `202` or MQTTS `CONNACK=0` and the old credential is rejected (`401` / `rc=5`).
4. **Clean Git history if committed:** Removing the line in a follow-up commit still leaves it visible in history—rewrite history with `git filter-repo` (or BFG) and force-push after rotating.

## Routine Cadence

- Rotate lab keys at least once every **90 days**, on cohort completion, or whenever an intern leaves the project.
- Keep `ROOT_CA_PEM` / CA certificate bundles updated when issuers rotate chains (for example, Let's Encrypt root transitions) rather than turning off TLS verification.

## Wi-Fi Layer Security (Farm & Lab Networks)

- **Minimum standard:** **WPA2-PSK (AES/CCMP)** on farm APs; **WPA3-Personal/Enterprise** preferred on newer hardware. Avoid open or shared guest Wi-Fi for actuator and sensor nodes.
- **Network segmentation:** Place IoT nodes on a dedicated VLAN separated from office/intern laptops, allowing outbound `443/TCP` (HTTPS) or `8883/TCP` (MQTTS) only as required.
- **WPA2-Enterprise awareness (802.1X EAP):** Larger commercial farms and campuses sometimes require per-user/per-device EAP authentication instead of a shared PSK. ESP32 supports PEAP/EAP flows—for example, `WiFi.begin(ssid, WPA2_AUTH_PEAP, EAP_IDENTITY, EAP_USERNAME, EAP_PASSWORD)` (check your installed Arduino-ESP32 core version's `esp_eap_client` / `esp_wpa2` documentation, since EAP headers changed across major core releases).
