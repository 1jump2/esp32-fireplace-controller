#include <Arduino.h>
#include <cc1101.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "config/provisioning.h"
#include "config/recovery.h"
#include "profiles/profiles.h"
#include "diagnostics/diagnostics.h"
#include "network/wifi/wifi.h"
#include "network/mqtt/mqtt.h"
#include "network/http/http.h"
#include "HardwareSerial.h"
#include "radio/library.h"

using namespace CC1101;

// ------------ USER CONFIG ------------

Config config;
Credentials credentials;
bool normalOperation = false;
bool setupActive = false;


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

  const bool configLoaded = loadConfig(config);
  const bool credentialsLoaded = loadCredentials(credentials);
  const auto status = Provisioning::status();
  if (!configLoaded || !credentialsLoaded || status == Provisioning::Status::StorageError) {
    Serial.println("[Setup] Storage unavailable or invalid; control disabled");
    return;
  }
  if (status == Provisioning::Status::Complete) {
    const auto recovery = Recovery::checkAtBoot(config);
    if (recovery == Recovery::Result::StorageError) {
      Serial.println("[Recovery] Storage failure; control disabled");
      return;
    }
    if (recovery == Recovery::Result::Requested) {
      setupActive = Provisioning::begin(config, credentials);
      return;
    }
  }
  if (status == Provisioning::Status::Unconfigured) {
    setupActive = Provisioning::begin(config, credentials);
    return;
  }
  if (credentials.wifiSsid.isEmpty() || !AuthPolicy::validToken(credentials.httpToken)) {
    Serial.println("[Setup] Invalid stored credentials; control disabled");
    return;
  }
  Wifi::begin(config, credentials);
  Http::begin(config, credentials);
  Mqtt::begin(config, credentials);
  normalOperation = true;
  if (!Rf::begin(activeProfile().radio)) {
    Serial.println(F("[RF] Initialisation failed"));
  } else if (Rf::rawSupported() && !RfLibrary::begin()) {
    Serial.println(F("[RF] Saved command storage unavailable"));
  }
  Serial.println(activeProfile().name);
  Diagnostics::print();
}

void loop() {
  if (setupActive) { Provisioning::tick(); return; }
  if (!normalOperation) { delay(100); return; }
  Rf::tick();
  Wifi::tick();

  Mqtt::tick();
  Rf::tick();

  Http::tick();
  // Local USB serial diagnostics; no RF transmission is triggered.
  while (Serial.available() > 0) {
    if (Serial.read() == '?') Diagnostics::print();
  }


}

