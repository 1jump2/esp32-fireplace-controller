#include "http.h"
#include "../../web/web.h"
#include "../../web/settings.h"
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
  String html;
  if (!loadConfig(stored) || !Web::renderSettings(stored, activeLocale, html)) {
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
  if (server->args() != 2 || !server->hasArg("device_name") || !server->hasArg("locale")) {
    error(400, "invalid_settings"); return;
  }
  Config candidate;
  if (!loadConfig(candidate)) { error(503, "settings_unavailable"); return; }
  candidate.deviceName = server->arg("device_name");
  candidate.webLanguage = server->arg("locale");
  if (!validateConfig(candidate)) { error(400, "invalid_settings"); return; }
  if (!saveConfig(candidate)) { error(503, "settings_storage_failure"); return; }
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
