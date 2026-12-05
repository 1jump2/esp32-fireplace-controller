#include <Arduino.h>
#include <cc1101.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <secrets.h>
#include "profiles/profiles.h"
#include "diagnostics/diagnostics.h"
#include "network/wifi/wifi.h"
#include "network/mqtt/mqtt.h"
#include "network/http/http.h"
#include "web/web.h"
#include "HardwareSerial.h"

using namespace CC1101;

// ------------ USER CONFIG ------------

Config config;
Credentials credentials;


bool decode_irange_remote(const uint8_t* data, size_t len, char* out, size_t out_len) {
  (void)data; (void)len;
  if (out && out_len) out[0] = '\0';
  return false;
}

bool decode_non_irange_remote(const uint8_t* data, size_t len, char* out, size_t out_len) {
  (void)data; (void)len;
  if (out && out_len) out[0] = '\0';
  return false;
}

// -------------------- ARDUINO SETUP / LOOP --------------------

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println(F("\n=== ESP32 Fireplace Controller ==="));

  if (!loadConfig(config)) Serial.println("[Config] Using defaults");
  if (!loadCredentials(credentials)) Serial.println("[Config] Credentials unavailable");
  // Temporary compatibility with existing local secrets.h installations.
  if (!credentials.wifiSsid.length() && strlen(WIFI_SSID)) {
    credentials.wifiSsid = WIFI_SSID;
    credentials.wifiPassword = WIFI_PASSWORD;
  }
  Wifi::begin(config, credentials);

  Http::begin(config, credentials, Web::page);

  if (!config.mqttHost.length() && strlen(MQTT_HOST)) {
    config.mqttHost = MQTT_HOST;
    credentials.mqttUsername = MQTT_USER;
    credentials.mqttPassword = MQTT_PASSWORD;
  }
  Mqtt::begin(config, credentials);
  if (!Rf::begin(activeProfile().radio)) {
    Serial.println(F("[RF] Initialisation failed"));
  }
  Serial.println(activeProfile().name);
  Diagnostics::print();
}

void loop() {
  Wifi::tick();

  Mqtt::tick();

  Http::tick();
  // Local USB serial diagnostics; no RF transmission is triggered.
  while (Serial.available() > 0) {
    if (Serial.read() == '?') Diagnostics::print();
  }


}

