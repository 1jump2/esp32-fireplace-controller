#include "provisioning.h"
#include <Preferences.h>
namespace {
constexpr char storageNamespace[] = "fc_setup";
constexpr char completionKey[] = "complete";
}
Provisioning::Status Provisioning::status() {
  Preferences p;
  if (!p.begin(storageNamespace, false)) return Status::StorageError;
  const bool complete = p.getBool(completionKey, false);
  p.end();
  return complete ? Status::Complete : Status::Unconfigured;
}
bool Provisioning::requestRecovery() {
  if (status() != Status::Complete) return false;
  Preferences p;
  if (!p.begin(storageNamespace, false)) return false;
  const bool ok = p.putBool(completionKey, false) == sizeof(bool);
  p.end();
  return ok;
}
bool Provisioning::complete(const Config& config, const Credentials& credentials) {
  if (status() != Status::Unconfigured || !validateConfig(config) ||
      credentials.wifiSsid.isEmpty() || !AuthPolicy::validToken(credentials.httpToken)) return false;
  if (!saveConfig(config) || !saveCredentials(credentials)) return false;
  Preferences p;
  if (!p.begin(storageNamespace, false)) return false;
  const bool ok = p.putBool(completionKey, true) == sizeof(bool);
  p.end();
  return ok;
}
