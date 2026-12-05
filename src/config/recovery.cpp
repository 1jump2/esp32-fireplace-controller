#include "recovery.h"
#include "provisioning.h"

Recovery::Result Recovery::checkAtBoot(const Config& config) {
  constexpr char command[] = "RECOVER";
  constexpr char confirmation[] = "CONFIRM";
  Serial.println("[Recovery] With the appliance safely off, type RECOVER followed by CONFIRM, each on its own line, during the boot window.");
  const uint32_t started = millis();
  bool armed = false;
  bool overflow = false;
  char line[sizeof(confirmation)] = {};
  size_t length = 0;
  while (millis() - started < config.recoveryWindowMs) {
    if (!Serial.available()) { delay(10); continue; }
    const int byte = Serial.read();
    if (byte < 0 || byte == '\r') continue;
    if (byte == '\n') {
      line[length] = '\0';
      if (!overflow && armed && strcmp(line, confirmation) == 0) {
        return Provisioning::requestRecovery() ? Result::Requested : Result::StorageError;
      }
      armed = !overflow && strcmp(line, command) == 0;
      if (armed) Serial.println("[Recovery] Type CONFIRM to reopen setup.");
      length = 0;
      overflow = false;
    } else if (length < sizeof(line) - 1) {
      line[length++] = static_cast<char>(byte);
    } else {
      overflow = true;
    }
  }
  return Result::NotRequested;
}
