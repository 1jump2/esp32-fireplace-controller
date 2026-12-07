#include "http.h"
#include "../../web/web.h"
#include "../../web/settings.h"
#include "../../config/settings.h"
#include "../../core/controller.h"
#include "../../radio/library.h"
#include "../../state/state.h"
#include "../../profiles/profiles.h"
#include "../../diagnostics/diagnostics.h"
#include "../mqtt/mqtt.h"
#include <memory>
#include <stdlib.h>
#include <cmath>

namespace {
std::unique_ptr<WebServer> server;
String token;
String activeLocale;
constexpr char api[] = "/api/v1";
void send(int status, const String& body) {
  server->sendHeader("Cache-Control", "no-store");
  server->send(status, "application/json", body);
}
void error(int status, const char* code) {
  send(status, String("{\"error\":\"") + code + "\"}");
}
bool authorized() {
  if (!AuthPolicy::validToken(token)) { error(503, "http_not_configured"); return false; }
  const String supplied = server->header("Authorization");
  const String expected = "Bearer " + token;
  if (supplied.length() != expected.length()) { error(401, "unauthorized"); return false; }
  unsigned char diff = 0;
  for (size_t i = 0; i < expected.length(); ++i) diff |= supplied[i] ^ expected[i];
  if (diff) { error(401, "unauthorized"); return false; }
  return true;
}
void settingsPage() {
  if (!authorized()) return;
  Config stored;
  Credentials credentials;
  String html;
  if (!loadConfig(stored) || !loadCredentials(credentials) || !Web::renderSettings(stored, credentials, activeLocale, html)) {
    error(503, "settings_unavailable"); return;
  }
  server->sendHeader("Cache-Control", "no-store");
  server->sendHeader("X-Content-Type-Options", "nosniff");
  server->sendHeader("Content-Security-Policy", "default-src 'none'; frame-ancestors 'none'; form-action 'none'");
  server->send(200, "text/html; charset=utf-8", html);
}
void updateSettings() {
  if (!authorized()) return;
  if (server->header("Content-Type") != "application/x-www-form-urlencoded") {
    error(415, "expected_form"); return;
  }
  const char* required[] = {"device_name", "locale", "wifi_ssid", "wifi_password",
    "mqtt_host", "mqtt_port", "mqtt_prefix", "mqtt_username", "mqtt_password", "http_token"};
  const char* optional[] = {"clear_wifi_password", "clear_mqtt_password"};
  for (const auto* key : required) {
    if (!server->hasArg(key)) { error(400, "invalid_settings"); return; }
  }
  for (int i = 0; i < server->args(); ++i) {
    const String key = server->argName(i);
    bool known = false;
    for (const auto* name : required) if (key == name) known = true;
    for (const auto* name : optional) if (key == name) known = true;
    for (int j = 0; j < i; ++j) if (key == server->argName(j)) known = false;
    if (!known) { error(400, "invalid_settings"); return; }
  }
  Config candidate;
  Credentials credentials;
  if (!loadConfig(candidate) || !loadCredentials(credentials)) { error(503, "settings_unavailable"); return; }
  candidate.deviceName = server->arg("device_name");
  candidate.webLanguage = server->arg("locale");
  candidate.mqttHost = server->arg("mqtt_host");
  candidate.mqttTopicPrefix = server->arg("mqtt_prefix");
  const String port = server->arg("mqtt_port");
  uint32_t number = 0;
  if (port.isEmpty() || port.length() > 5) { error(400, "invalid_settings"); return; }
  for (size_t i = 0; i < port.length(); ++i) {
    if (port[i] < '0' || port[i] > '9') { error(400, "invalid_settings"); return; }
    number = number * 10 + port[i] - '0';
  }
  if (!number || number > UINT16_MAX) { error(400, "invalid_settings"); return; }
  candidate.mqttPort = static_cast<uint16_t>(number);
  credentials.wifiSsid = server->arg("wifi_ssid");
  credentials.mqttUsername = server->arg("mqtt_username");
  const String wifiPassword = server->arg("wifi_password");
  const String mqttPassword = server->arg("mqtt_password");
  const String newToken = server->arg("http_token");
  const bool clearWifi = server->hasArg("clear_wifi_password");
  const bool clearMqtt = server->hasArg("clear_mqtt_password");
  if ((clearWifi && (server->arg("clear_wifi_password") != "1" || wifiPassword.length())) ||
      (clearMqtt && (server->arg("clear_mqtt_password") != "1" || mqttPassword.length()))) {
    error(400, "invalid_settings"); return;
  }
  if (clearWifi || wifiPassword.length()) credentials.wifiPassword = wifiPassword;
  if (clearMqtt || mqttPassword.length()) credentials.mqttPassword = mqttPassword;
  if (newToken.length()) credentials.httpToken = newToken;
  const auto result = Settings::save(candidate, credentials);
  if (result == Settings::Result::Invalid) { error(400, "invalid_settings"); return; }
  if (result != Settings::Result::Saved) { error(503, "settings_storage_failure"); return; }
  send(200, "{\"saved\":true,\"restart_required\":true}");
}
void state() {
  if (!authorized()) return;
  const auto& s = State::current();
  send(200, String("{\"state\":\"") + State::name(s.observed)
    + "\",\"requested\":\"" + State::name(s.requested)
    + "\",\"transmitted\":\"" + State::name(s.transmitted)
    + "\",\"heating\":\"" + State::name(s.heating) + "\"}");
}
void capabilities() {
  if (!authorized()) return;
  const auto& p = activeProfile();
  String json = "[";
  for (size_t i = 0; i < p.commandCount; ++i) {
    if (i) json += ',';
    json += '"'; json += commandName(p.commands[i].command); json += '"';
  }
  send(200, json + "]");
}
void command() {
  if (!authorized()) return;
  if (server->header("Content-Type") != "text/plain") { error(415, "expected_text_plain"); return; }
  const String body = server->arg("plain");
  Command cmd;
  if (!body.length() || body.length() > 16 || !parseCommand(body.c_str(), cmd) ||
      body != commandName(cmd)) { error(400, "invalid_command"); return; }
  if (Rf::busy()) { error(409, "radio_busy"); return; }
  const auto result = Controller::execute(cmd);
  Mqtt::publishState();
  if (!result.ok()) {
    if (result.error == CommandError::Unsupported) error(422, "unsupported_command");
    else error(503, "radio_failure");
    return;
  }
  send(200, String("{\"command\":\"") + commandName(cmd) + "\",\"transmitted\":true}");
}
bool unsignedField(const String& s, uint32_t& out) {
  if (!s.length() || s.length() > 10) return false;
  uint32_t n = 0;
  for (size_t i = 0; i < s.length(); ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
    const uint32_t digit = s[i] - '0';
    if (n > (UINT32_MAX - digit) / 10) return false;
    n = n * 10 + digit;
  }
  out = n;
  return true;
}
void rfError(Rf::Result result) {
  switch (result.error) {
    case Rf::Error::Busy: error(409, "radio_busy"); break;
    case Rf::Error::NoCapture: error(409, "capture_not_available"); break;
    case Rf::Error::Unsupported: error(422, "raw_modulation_unsupported"); break;
    case Rf::Error::InvalidPayload: error(400, "invalid_capture_options"); break;
    default: error(503, "radio_failure"); break;
  }
}
String rawJson() {
  const auto c = Rf::rawConfig();
  return String("{\"supported\":") + (Rf::rawSupported() ? "true" : "false")
    + ",\"frequency_mhz\":" + String(c.frequencyMhz, 4)
    + ",\"datarate_kbaud\":" + String(c.dataRateKbaud, 4)
    + ",\"rx_bw_khz\":" + String(c.bandwidthKhz, 4)
    + ",\"deviation_khz\":" + String(c.deviationKhz, 4)
    + ",\"power_dbm\":" + static_cast<int>(c.powerDbm)
    + ",\"max_power_dbm\":" + static_cast<int>(Rf::rawMaxPower())
    + ",\"agc2\":" + c.agc2 + ",\"agc1\":" + c.agc1 + ",\"agc0\":" + c.agc0
    + ",\"wait_ms\":" + c.options.waitMs + ",\"duration_ms\":" + c.options.durationMs
    + ",\"quiet_ms\":" + c.options.quietMs + ",\"threshold_dbm\":" + c.options.thresholdDbm
    + ",\"pulse_limit\":" + c.options.pulseLimit
    + ",\"auto_threshold\":" + (c.options.autoThreshold ? "true" : "false")
    + ",\"fixed_window\":" + (c.options.fixedWindow ? "true" : "false") + "}";
}
void rawGet() { if (authorized()) send(200, rawJson()); }
bool decimalField(const String& input, double& number) {
  if (input.isEmpty() || input.length() > 20) return false;
  for (size_t i = 0; i < input.length(); ++i) {
    const char c = input[i];
    if (!(c >= '0' && c <= '9') && c != '.' && !(i == 0 && c == '-')) return false;
  }
  char* end = nullptr;
  number = strtod(input.c_str(), &end);
  return end != input.c_str() && *end == '\0' && std::isfinite(number);
}
void rawSet() {
  if (!authorized()) return;
  if (server->header("Content-Type") != "application/x-www-form-urlencoded") { error(415, "expected_form"); return; }
  const String action = server->arg("action");
  auto c = Rf::rawConfig();
  if (action == "defaults" || action == "diagnostic") {
    if (server->args() != 1) { error(400, "invalid_rf_config"); return; }
    c = action == "defaults" ? Rf::rawDefaults() : Rf::diagnosticConfig();
  } else if (action == "apply" || action == "save") {
    const char* keys[] = {"frequency_mhz","datarate_kbaud","rx_bw_khz","deviation_khz","power_dbm",
      "agc2","agc1","agc0","wait_ms","duration_ms","quiet_ms","threshold_dbm","pulse_limit","auto_threshold","fixed_window"};
    if (server->args() != sizeof(keys)/sizeof(keys[0]) + 1) { error(400, "invalid_rf_config"); return; }
    double v[sizeof(keys)/sizeof(keys[0])];
    for (size_t i=0;i<sizeof(keys)/sizeof(keys[0]);++i) {
      if (!server->hasArg(keys[i]) || !decimalField(server->arg(keys[i]), v[i]) ||
          (i >= 4 && (v[i] != trunc(v[i]) || v[i] < -110 || v[i] > 30000))) {
        error(400, "invalid_rf_config"); return;
      }
    }
    if (v[4] < -30 || v[4] > Rf::rawMaxPower() || v[5]<0 || v[5]>255 || v[6]<0 || v[6]>255 ||
        v[7]<0 || v[7]>255 || v[8]<0 || v[9]<0 || v[10]<0 || v[11]<-110 || v[11]>-20 ||
        v[12]<0 || v[13]<0 || v[13]>1 || v[14]<0 || v[14]>1) { error(400, "invalid_rf_config"); return; }
    c.frequencyMhz=v[0]; c.dataRateKbaud=v[1]; c.bandwidthKhz=v[2]; c.deviationKhz=v[3]; c.powerDbm=v[4];
    c.agc2=v[5]; c.agc1=v[6]; c.agc0=v[7]; c.options.waitMs=v[8]; c.options.durationMs=v[9];
    c.options.quietMs=v[10]; c.options.thresholdDbm=v[11]; c.options.pulseLimit=v[12];
    c.options.autoThreshold=v[13]; c.options.fixedWindow=v[14];
  } else { error(400, "invalid_rf_config"); return; }
  const auto result = Rf::configureRaw(c, action == "save");
  if (!result.ok()) { rfError(result); return; }
  send(200, rawJson());
}
void captureStart() {
  if (!authorized()) return;
  Rf::CaptureOptions options = Rf::rawConfig().options;
  if (server->args() && server->header("Content-Type") != "application/x-www-form-urlencoded") {
    error(415, "expected_form"); return;
  }
  for (int i = 0; i < server->args(); ++i) {
    const String key = server->argName(i);
    const String value = server->arg(i);
    for (int j = 0; j < i; ++j) if (key == server->argName(j)) {
      error(400, "invalid_capture_options"); return;
    }
    uint32_t number = 0;
    if (key == "threshold_dbm") {
      if (value.length() < 2 || value[0] != '-' || !unsignedField(value.substring(1), number) || number > 110) {
        error(400, "invalid_capture_options"); return;
      }
      options.thresholdDbm = -static_cast<int16_t>(number);
    } else {
      if (!unsignedField(value, number)) { error(400, "invalid_capture_options"); return; }
      if (key == "wait_ms") options.waitMs = number;
      else if (key == "duration_ms") options.durationMs = number;
      else if (key == "quiet_ms") options.quietMs = number;
      else if (key == "pulse_limit") options.pulseLimit = number;
      else if (key == "auto_threshold" && number <= 1) options.autoThreshold = number;
      else if (key == "fixed_window" && number <= 1) options.fixedWindow = number;
      else { error(400, "invalid_capture_options"); return; }
    }
  }
  const auto result = Rf::startCapture(options);
  if (!result.ok()) { rfError(result); return; }
  send(202, String("{\"id\":") + Rf::captureInfo().id + ",\"status\":\"" + Rf::captureStatusName(Rf::captureInfo().status) + "\"}");
}
void captureGet() {
  if (!authorized()) return;
  const auto c = Rf::captureInfo();
  String json;
  // At most 8 characters per signed pulse, plus bounded metadata.
  if (!json.reserve(512 + c.count * 12)) { error(503, "capture_memory"); return; }
  json = String("{\"id\":") + c.id + ",\"status\":\"" + Rf::captureStatusName(c.status) + "\"";
  if (c.status != Rf::CaptureStatus::Empty) {
    json += String(",\"frequency_mhz\":") + String(c.radio.freq_mhz, 3)
      + ",\"modulation\":" + static_cast<unsigned>(c.radio.modulation)
      + ",\"datarate_kbaud\":" + String(c.radio.datarate_kbaud, 3)
      + ",\"rx_bw_khz\":" + String(c.radio.rx_bw_khz, 3)
      + ",\"deviation_khz\":" + String(c.radio.deviation_khz, 3)
      + ",\"power_dbm\":" + static_cast<int>(c.radio.power_dbm)
      + ",\"peak_rssi_dbm\":" + c.peakRssiDbm
      + ",\"live_rssi_dbm\":" + c.liveRssiDbm
      + ",\"background_dbm\":" + c.backgroundDbm
      + ",\"wait_ms\":" + c.options.waitMs
      + ",\"duration_ms\":" + c.options.durationMs
      + ",\"quiet_ms\":" + c.options.quietMs
      + ",\"threshold_dbm\":" + c.options.thresholdDbm
      + ",\"pulse_limit\":" + c.options.pulseLimit;
  }
  json += String(",\"count\":") + c.count + ",\"duration_us\":" + c.durationUs + ",\"pulses_us\":[";
  for (size_t i = 0; i < c.count; ++i) {
    if (i) json += ',';
    json += Rf::capturePulse(i);
  }
  json += "]}";
  send(200, json);
}
void recordRawOutcome(const Rf::Result& result) {
  if (result.ok() || result.error == Rf::Error::DriverError) {
    State::recordRawTransmission();
    Mqtt::publishState();
  }
}
String jsonName(const String& name) {
  String out = "\"";
  for (size_t i = 0; i < name.length(); ++i) {
    if (name[i] == '"' || name[i] == '\\') out += '\\';
    out += name[i];
  }
  return out + "\"";
}
struct LibraryJson {
  String direct, children;
  bool append(uint16_t slot, uint32_t child, const RfLibrary::Slot& record) {
    String& list = child ? children : direct;
    if (list.length() && !list.concat(',')) return false;
    String row = String("{\"slot\":") + slot + ",\"child\":" + child
      + ",\"saved\":" + (record.saved ? "true" : "false")
      + ",\"damaged\":" + (record.damaged ? "true" : "false")
      + ",\"name\":" + jsonName(record.name) + ",\"revision\":" + record.revision
      + ",\"count\":" + record.count + ",\"duration_us\":" + record.durationUs + "}";
    return row.length() && list.concat(row);
  }
};
void sendLibrary() {
  LibraryJson records;
  if (RfLibrary::ready() && !RfLibrary::visit([](uint16_t slot, uint32_t child,
      const RfLibrary::Slot& record, void* context) {
    return static_cast<LibraryJson*>(context)->append(slot, child, record);
  }, &records)) { error(503, "library_storage_unavailable"); return; }
  String json;
  if (!json.reserve(160 + records.direct.length() + records.children.length())) {
    error(503, "library_memory"); return;
  }
  json = String("{\"available\":") + (RfLibrary::ready() ? "true" : "false")
    + ",\"slot_count\":" + RfLibrary::slotCount() + ",\"max_slots\":" + RfLibrary::maxSlots
    + ",\"max_records\":" + RfLibrary::maxRecords + ",\"slots\":[";
  json += records.direct;
  json += "],\"children\":[";
  json += records.children;
  json += "]}";
  send(200, json);
}
void libraryGet() { if (authorized()) sendLibrary(); }
void librarySet() {
  if (!authorized()) return;
  if (server->header("Content-Type") != "application/x-www-form-urlencoded") { error(415, "expected_form"); return; }
  const auto action = server->arg("action");
  const bool hasChild = server->hasArg("child");
  const auto expected = (action == "expand" ? 1 : action == "save" || action == "add_child" ? 4 :
    (action == "rename" || action == "replay") ? 3 : 2) + (hasChild ? 1 : 0);
  if (server->args() != expected || !server->hasArg("action")) { error(400, "invalid_library_request"); return; }
  for (int i = 0; i < server->args(); ++i)
    for (int j = 0; j < i; ++j)
      if (server->argName(i) == server->argName(j)) { error(400, "invalid_library_request"); return; }
  uint32_t slot = 0, captureId = 0, child = 0;
  if (hasChild && (action == "expand" || action == "add_child" ||
      !unsignedField(server->arg("child"), child))) { error(400, "invalid_child"); return; }
  if (action != "expand" && (!unsignedField(server->arg("slot"), slot) || !slot || slot > RfLibrary::maxSlots)) {
    error(400, "invalid_slot"); return;
  }
  RfLibrary::Result result;
  if (action == "expand") result = RfLibrary::expand();
  else if (action == "save") {
    if (!unsignedField(server->arg("capture_id"), captureId) || !captureId ||
        (server->arg("replace") != "0" && server->arg("replace") != "1")) {
      error(400, "invalid_library_request"); return;
    }
    result = RfLibrary::save(slot, captureId, server->arg("replace") == "1", child);
  } else if (action == "add_child") {
    if (!unsignedField(server->arg("capture_id"), captureId) || !captureId || !server->hasArg("name")) {
      error(400, "invalid_library_request"); return;
    }
    result = RfLibrary::addChild(slot, captureId, server->arg("name"));
  } else if (action == "rename" && server->hasArg("name")) result = RfLibrary::rename(slot, server->arg("name"), child);
  else if (action == "clear") result = RfLibrary::clear(slot, child);
  else if (action == "replay") {
    uint32_t revision;
    if (!unsignedField(server->arg("revision"), revision)) { error(400, "invalid_library_request"); return; }
    result = RfLibrary::replay(slot, revision, child);
  }
  else { error(400, "invalid_library_request"); return; }
  if (action == "replay" && (result.ok() || result.error == RfLibrary::Error::Radio)) recordRawOutcome(result.radio);
  if (!result.ok()) {
    switch (result.error) {
      case RfLibrary::Error::Busy: error(409, "radio_busy"); break;
      case RfLibrary::Error::Conflict: error(409, "capture_or_slot_changed"); break;
      case RfLibrary::Error::Empty: error(404, "slot_empty"); break;
      case RfLibrary::Error::Invalid: error(400, "invalid_library_request"); break;
      case RfLibrary::Error::InvalidSignalConfig: error(400, "invalid_signal_config"); break;
      case RfLibrary::Error::InvalidWaveform: error(400, "invalid_waveform"); break;
      case RfLibrary::Error::Radio: rfError(result.radio); break;
      default: error(503, "library_storage_unavailable"); break;
    }
    return;
  }
  if (action == "replay") send(200, String("{\"slot\":") + slot + ",\"child\":" + child + ",\"transmitted\":true}");
  else sendLibrary();
}
void captureReplay() {
  if (!authorized()) return;
  if (server->header("Content-Type") != "text/plain") { error(415, "expected_text_plain"); return; }
  uint32_t id;
  if (!unsignedField(server->arg("plain"), id) || !id) { error(400, "invalid_capture_id"); return; }
  const auto result = Rf::replay(id);
  recordRawOutcome(result);
  if (!result.ok()) { rfError(result); return; }
  send(200, String("{\"id\":") + id + ",\"transmitted\":true}");
}
}
void Http::begin(const Config& config, const Credentials& credentials) {
  token = credentials.httpToken;
  activeLocale = config.webLanguage;
  server.reset(new WebServer(config.httpPort));
  const char* headers[] = {"Authorization", "Content-Type"};
  server->collectHeaders(headers, 2);
  Web::registerRoutes(*server, {config.deviceName, config.webLanguage, api, config.webPollMs,
    config.webRequestTimeoutMs, AuthPolicy::minTokenLength, AuthPolicy::maxTokenLength, token});
  server->on(String(api) + "/state", HTTP_GET, state);
  server->on(String(api) + "/capabilities", HTTP_GET, capabilities);
  server->on(String(api) + "/diagnostics", HTTP_GET, [] {
    if (authorized()) send(200, Diagnostics::snapshot());
  });
  server->on(String(api) + "/commands", HTTP_POST, command);
  server->on(String(api) + "/rf/library", HTTP_GET, libraryGet);
  server->on(String(api) + "/rf/library", HTTP_POST, librarySet);
  server->on(String(api) + "/rf/config", HTTP_GET, rawGet);
  server->on(String(api) + "/rf/config", HTTP_POST, rawSet);
  server->on(String(api) + "/rf/capture", HTTP_POST, captureStart);
  server->on(String(api) + "/rf/capture", HTTP_GET, captureGet);
  server->on(String(api) + "/rf/transmit", HTTP_POST, captureReplay);
  server->on((String(api) + "/settings").c_str(), HTTP_GET, settingsPage);
  server->on((String(api) + "/settings").c_str(), HTTP_POST, updateSettings);
  server->onNotFound([] { error(404, "not_found"); });
  server->begin();
}
void Http::tick() { if (server) server->handleClient(); }
