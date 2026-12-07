#include "http.h"
#include "../../web/web.h"
#include "../../web/settings.h"
#include "../../config/settings.h"
#include "../../core/controller.h"
#include "../../state/state.h"
#include "../../profiles/profiles.h"
#include "../../diagnostics/diagnostics.h"
#include "../mqtt/mqtt.h"
#include <memory>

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
    + "\",\"heating\":\"" + State::name(s.heating) + "\",\"radio_ready\":" + (Rf::ready() ? "true" : "false") + "}");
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
  const auto result = Controller::execute(cmd);
  Mqtt::publishState();
  if (!result.ok()) {
    if (result.error == CommandError::Unsupported) error(422, "unsupported_command");
    else error(503, "radio_failure");
    return;
  }
  send(200, String("{\"command\":\"") + commandName(cmd) + "\",\"transmitted\":true}");
}
}
void Http::begin(const Config& config, const Credentials& credentials) {
  token = credentials.httpToken;
  activeLocale = config.webLanguage;
  server.reset(new WebServer(config.httpPort));
  const char* headers[] = {"Authorization", "Content-Type"};
  server->collectHeaders(headers, 2);
  Web::registerRoutes(*server, {config.deviceName, config.webLanguage, api, config.webPollMs,
    config.webRequestTimeoutMs, AuthPolicy::minTokenLength, AuthPolicy::maxTokenLength});
  server->on(String(api) + "/state", HTTP_GET, state);
  server->on(String(api) + "/capabilities", HTTP_GET, capabilities);
  server->on(String(api) + "/diagnostics", HTTP_GET, [] {
    if (authorized()) send(200, Diagnostics::snapshot());
  });
  server->on(String(api) + "/commands", HTTP_POST, command);
  server->on((String(api) + "/settings").c_str(), HTTP_GET, settingsPage);
  server->on((String(api) + "/settings").c_str(), HTTP_POST, updateSettings);
  server->onNotFound([] { error(404, "not_found"); });
  server->begin();
}
void Http::tick() { if (server) server->handleClient(); }
