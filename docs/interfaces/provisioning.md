# Initial provisioning

On an unprovisioned device, connect over USB serial at the configured monitor speed. The firmware prints a device-specific temporary Wi-Fi network name, randomly generated WPA password, API bearer token and setup URL. Keep the console private. No shared default password or compile-time secrets file is used.

Connect to that network and open the printed URL. Enter device name, Wi-Fi SSID/password and a supported language code. The firmware checks Wi-Fi association before saving existing configuration and credential stores, then writes a separate completion marker last and restarts. Setup is isolated from normal HTTP, MQTT and RF control; requests are restricted to the AP interface and same-origin POSTs. The temporary AP expires after the configured setup timeout. Restart to retry incomplete setup. A completed device never starts setup automatically on Wi-Fi loss.

Existing pre-provisioning installations must run initial setup once. MQTT settings management and recovery are not included. NVS writes are not transactional or encrypted; the completion marker gates normal operation. USB serial intentionally exposes initial secrets to the physically connected operator. HTTP remains plaintext inside the password-protected AP. Compilation and physical validation are outstanding.
