#include "http.h"
#include "../../web/web.h"
#include "../../core/controller.h"
#include "../../state/state.h"
#include "../../profiles/profiles.h"
#include "../../diagnostics/diagnostics.h"
#include "../mqtt/mqtt.h"
#include <memory>

namespace {
std::unique_ptr<WebServer> server;
String token;
String deviceName;
uint32_t pollMs, requestTimeoutMs;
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
  deviceName = config.deviceName;
  pollMs = config.webPollMs;
  requestTimeoutMs = config.webRequestTimeoutMs;
  server.reset(new WebServer(config.httpPort));
  const char* headers[] = {"Authorization", "Content-Type"};
  server->collectHeaders(headers, 2);
  Web::registerRoutes(*server);
  server->on("/web-config", HTTP_GET, [] {
    send(200, String("{\"apiBase\":\"") + api + "\",\"pollMs\":" + pollMs
      + ",\"requestTimeoutMs\":" + requestTimeoutMs + ",\"minTokenLength\":" + AuthPolicy::minTokenLength
      + ",\"maxTokenLength\":" + AuthPolicy::maxTokenLength + "}");
  });
  // Public display name only; no credentials, identifiers or appliance state.
  server->on(String(api) + "/device/name", HTTP_GET, [] {
    server->sendHeader("Cache-Control", "no-store");
    server->sendHeader("X-Content-Type-Options", "nosniff");
    server->send(200, "text/plain; charset=utf-8", deviceName);
  });
  server->on(String(api) + "/state", HTTP_GET, state);
  server->on(String(api) + "/capabilities", HTTP_GET, capabilities);
  server->on(String(api) + "/diagnostics", HTTP_GET, [] {
    if (authorized()) send(200, Diagnostics::snapshot());
  });
  server->on(String(api) + "/commands", HTTP_POST, command);
  server->onNotFound([] { error(404, "not_found"); });
  server->begin();
}
void Http::tick() { if (server) server->handleClient(); }
