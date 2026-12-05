#include "wifi.h"
#include <WiFi.h>

namespace {
enum class Phase { Disabled, Waiting, Connecting, Connected };
Phase phase = Phase::Disabled;
String ssid, password;
uint32_t timeoutMs, retryMs, since;
void attempt(uint32_t now) {
  WiFi.begin(ssid.c_str(), password.c_str());
  since = now;
  phase = Phase::Connecting;
}
}
void Wifi::begin(const Config& config, const Credentials& credentials) {
  ssid = credentials.wifiSsid;
  password = credentials.wifiPassword;
  timeoutMs = config.wifiTimeoutMs;
  retryMs = config.wifiRetryMs;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  phase = Phase::Disabled;
  if (ssid.length()) attempt(millis());
}
bool Wifi::connected() { return WiFi.status() == WL_CONNECTED; }
void Wifi::tick() {
  if (phase == Phase::Disabled) return;
  const uint32_t now = millis();
  if (connected()) {
    if (phase != Phase::Connected) {
      Serial.print("[WiFi] Connected: ");
      Serial.println(WiFi.localIP());
      phase = Phase::Connected;
    }
    return;
  }
  if (phase == Phase::Connected ||
      (phase == Phase::Connecting && now - since >= timeoutMs)) {
    WiFi.disconnect();
    phase = Phase::Waiting;
    since = now;
  } else if (phase == Phase::Waiting && now - since >= retryMs) {
    attempt(now);
  }
}
const char* Wifi::status() {
  if (connected()) return "connected";
  switch (phase) {
    case Phase::Disabled: return "not_configured";
    case Phase::Connecting: return "connecting";
    default: return "waiting";
  }
}
