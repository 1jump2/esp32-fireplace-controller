# Wi-Fi lifecycle

Wi-Fi uses stored credentials and configured timeout/retry intervals. During migration, main.cpp falls back to local secrets.h when no stored SSID exists. No credentials are printed. The station retries cooperatively without deliberate delay loops or device resets. Missing credentials leave Wi-Fi disabled. The legacy MQTT adapter still has blocking retries until its own migration. Provisioning and hardware validation remain outstanding.
