#include "diagnostics.h"
#include "../network/wifi/wifi.h"
#include "../network/mqtt/mqtt.h"
#include "../profiles/profiles.h"
#include "../state/state.h"

namespace {
uint32_t attempts = 0, successes = 0, failures = 0;
const char* lastCommand = nullptr;
const char* lastResult = "none";
const char* lastRadioError = nullptr;
int lastDriverStatus = 0;
const char* resultName(const CommandResult& result) {
  if (result.ok()) return "transmitted";
  if (result.error == CommandError::Unsupported) return "unsupported";
  switch (result.radio.error) {
    case Rf::Error::NotReady: return "radio_not_ready";
    case Rf::Error::InvalidPayload: return "invalid_payload";
    default: return "driver_error";
  }
}
}

void Diagnostics::recordCommand(Command command, const CommandResult& result) {
  ++attempts;
  if (result.ok()) ++successes; else ++failures;
  lastCommand = commandName(command);
  lastResult = resultName(result);
}
void Diagnostics::recordRadioError(const char* operation, CC1101::Status status) {
  lastRadioError = operation;
  lastDriverStatus = static_cast<int>(status);
}
String Diagnostics::snapshot() {
  const auto& profile = activeProfile();
  const auto& state = State::current();
  String json;
  json.reserve(768);
  json = "{\"profile\":\"";
  json += profile.id;
  json += "\",\"radio_ready\":";
  json += Rf::ready() ? "true" : "false";
  json += ",\"wifi_status\":\""; json += Wifi::status(); json += "\"";
  json += ",\"mqtt_status\":\""; json += Mqtt::status(); json += "\"";
  json += ",\"frequency_mhz\":";
  json += String(profile.radio.freq_mhz, 3);
  json += ",\"uptime_ms\":";
  json += String(millis());
  json += ",\"free_heap_bytes\":";
  json += String(ESP.getFreeHeap());
  json += ",\"commands\":[";
  for (size_t i = 0; i < profile.commandCount; ++i) {
    if (i) json += ',';
    json += '"';
    json += commandName(profile.commands[i].command);
    json += '"';
  }
  json += "],\"attempts\":"; json += String(attempts);
  json += ",\"successes\":"; json += String(successes);
  json += ",\"failures\":"; json += String(failures);
  json += ",\"last_command\":";
  if (lastCommand) { json += '"'; json += lastCommand; json += '"'; }
  else json += "null";
  json += ",\"last_result\":\""; json += lastResult;
  json += "\",\"last_radio_error\":";
  if (lastRadioError) { json += '"'; json += lastRadioError; json += '"'; }
  else json += "null";
  json += ",\"last_driver_status\":";
  if (lastRadioError) json += String(lastDriverStatus); else json += "null";
  json += ",\"observed\":\""; json += State::name(state.observed);
  json += "\",\"heating\":\""; json += State::name(state.heating);
  json += "\"}";
  return json;
}
void Diagnostics::print() { Serial.println(snapshot()); }
