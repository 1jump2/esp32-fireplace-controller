#include "config.h"
#include "../web/language.h"
#include <Preferences.h>

namespace {
constexpr char storageNamespace[] = "fc_config";
}

bool validateConfig(const Config& c) {
  return c.deviceName.length() > 0 && c.deviceName.length() <= 64 &&
         c.mqttHost.length() <= 253 && c.mqttPort > 0 &&
         c.mqttTopicPrefix.length() > 0 && c.mqttTopicPrefix.length() <= 128 &&
         c.mqttTopicPrefix.indexOf('+') < 0 && c.mqttTopicPrefix.indexOf('#') < 0 &&
         c.mqttMaxRetries > 0 && c.mqttRetryMs > 0 &&
         c.wifiRetryMs > 0 && c.wifiTimeoutMs >= c.wifiRetryMs &&
         c.httpPort > 0 && c.recoveryWindowMs > 0 && c.recoveryWindowMs <= 60000 && c.setupTimeoutMs > 0 && Language::available(c.webLanguage) && c.webPollMs >= 250 && c.webPollMs <= 60000 &&
         c.webRequestTimeoutMs >= 1000 && c.webRequestTimeoutMs <= 120000;
}

bool loadConfig(Config& config) {
  Preferences p;
  Config c;
  if (!p.begin(storageNamespace, false)) return false;
  c.deviceName = p.getString("name", c.deviceName);
  c.mqttHost = p.getString("mqtt_host", c.mqttHost);
  c.mqttPort = p.getUShort("mqtt_port", c.mqttPort);
  c.mqttTopicPrefix = p.getString("mqtt_prefix", c.mqttTopicPrefix);
  c.mqttMaxRetries = p.getUChar("mqtt_retries", c.mqttMaxRetries);
  c.mqttRetryMs = p.getUInt("mqtt_retry_ms", c.mqttRetryMs);
  c.wifiTimeoutMs = p.getUInt("wifi_timeout", c.wifiTimeoutMs);
  c.wifiRetryMs = p.getUInt("wifi_retry_ms", c.wifiRetryMs);
  c.httpPort = p.getUShort("http_port", c.httpPort);
  c.recoveryWindowMs = p.getUInt("recovery_ms", c.recoveryWindowMs);
  c.setupTimeoutMs = p.getUInt("setup_timeout", c.setupTimeoutMs);
  c.webLanguage = p.getString("web_language", c.webLanguage);
  c.webPollMs = p.getUInt("web_poll_ms", c.webPollMs);
  c.webRequestTimeoutMs = p.getUInt("web_timeout_ms", c.webRequestTimeoutMs);
  p.end();
  if (!validateConfig(c)) return false;
  config = c;
  return true;
}

bool saveConfig(const Config& c) {
  if (!validateConfig(c)) return false;
  Preferences p;
  if (!p.begin(storageNamespace, false)) return false;
  // Preferences writes individual keys; this is not a transactional update.
  bool ok = p.putString("name", c.deviceName) == c.deviceName.length();
  ok = (c.mqttHost.isEmpty() ? (!p.isKey("mqtt_host") || p.remove("mqtt_host")) : p.putString("mqtt_host", c.mqttHost) == c.mqttHost.length()) && ok;
  ok = (p.putUShort("mqtt_port", c.mqttPort) == sizeof(c.mqttPort)) && ok;
  ok = (p.putString("mqtt_prefix", c.mqttTopicPrefix) == c.mqttTopicPrefix.length()) && ok;
  ok = (p.putUChar("mqtt_retries", c.mqttMaxRetries) == sizeof(c.mqttMaxRetries)) && ok;
  ok = (p.putUInt("mqtt_retry_ms", c.mqttRetryMs) == sizeof(c.mqttRetryMs)) && ok;
  ok = (p.putUInt("wifi_timeout", c.wifiTimeoutMs) == sizeof(c.wifiTimeoutMs)) && ok;
  ok = (p.putUInt("wifi_retry_ms", c.wifiRetryMs) == sizeof(c.wifiRetryMs)) && ok;
  ok = (p.putUShort("http_port", c.httpPort) == sizeof(c.httpPort)) && ok;
  ok = (p.putUInt("recovery_ms", c.recoveryWindowMs) == sizeof(c.recoveryWindowMs)) && ok;
  ok = (p.putUInt("setup_timeout", c.setupTimeoutMs) == sizeof(c.setupTimeoutMs)) && ok;
  ok = (p.putString("web_language", c.webLanguage) == c.webLanguage.length()) && ok;
  ok = (p.putUInt("web_poll_ms", c.webPollMs) == sizeof(c.webPollMs)) && ok;
  ok = (p.putUInt("web_timeout_ms", c.webRequestTimeoutMs) == sizeof(c.webRequestTimeoutMs)) && ok;
  p.end();
  return ok;
}

String deviceId() {
  const uint64_t mac = ESP.getEfuseMac();
  char id[24];
  snprintf(id, sizeof(id), "fireplace-%012llx",
           static_cast<unsigned long long>(mac & 0xffffffffffffULL));
  return String(id);
}
