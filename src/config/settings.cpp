#include "settings.h"
Settings::Result Settings::save(const Config& config, const Credentials& credentials) {
  if (!validateConfig(config) || !validateCredentials(credentials) ||
      credentials.wifiSsid.isEmpty() || !AuthPolicy::validToken(credentials.httpToken) ||
      (config.mqttHost.length() && (credentials.mqttUsername.isEmpty() || credentials.mqttPassword.isEmpty())))
    return Result::Invalid;
  if (!saveConfig(config) || !saveCredentials(credentials)) return Result::StorageError;
  return Result::Saved;
}
