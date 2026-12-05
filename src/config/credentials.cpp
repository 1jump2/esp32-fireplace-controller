#include "credentials.h"
#include <Preferences.h>

namespace {
constexpr char storageNamespace[] = "fc_credentials";

// NVS is not encrypted merely by using a separate namespace.
bool writeString(Preferences& p, const char* key, const String& value) {
  if (value.isEmpty()) {
    return !p.isKey(key) || p.remove(key);
  }
  return p.putString(key, value) == value.length();
}
}

bool loadCredentials(Credentials& credentials) {
  Preferences p;
  if (!p.begin(storageNamespace, false)) return false;
  Credentials c;
  c.wifiSsid = p.getString("wifi_ssid", "");
  c.wifiPassword = p.getString("wifi_password", "");
  c.mqttUsername = p.getString("mqtt_user", "");
  c.mqttPassword = p.getString("mqtt_password", "");
  c.httpToken = p.getString("http_token", "");
  p.end();
  credentials = c;
  return true;
}

bool validateCredentials(const Credentials& c) {
  return !(c.wifiSsid.length() > 32 || c.wifiPassword.length() > 64 ||
      c.mqttUsername.length() > 256 || c.mqttPassword.length() > 256 ||
      (c.httpToken.length() && !AuthPolicy::validToken(c.httpToken)));
}

bool saveCredentials(const Credentials& c) {
  if (!validateCredentials(c)) return false;
  Preferences p;
  if (!p.begin(storageNamespace, false)) return false;
  // Individual writes are not transactional.
  bool ok = writeString(p, "wifi_ssid", c.wifiSsid);
  ok = writeString(p, "wifi_password", c.wifiPassword) && ok;
  ok = writeString(p, "mqtt_user", c.mqttUsername) && ok;
  ok = writeString(p, "mqtt_password", c.mqttPassword) && ok;
  ok = writeString(p, "http_token", c.httpToken) && ok;
  p.end();
  return ok;
}

bool clearCredentials() {
  Preferences p;
  if (!p.begin(storageNamespace, false)) return false;
  const bool ok = p.clear();
  p.end();
  return ok;
}
