#include "../../config/provisioning.h"
#include "../../web/language.h"
#include "../../web/template.h"
#include "../../web/web.h"
#include "web_assets.generated.h"
#include <WiFi.h>
#include <esp_system.h>
#include <memory>

namespace {
std::unique_ptr<WebServer> server;
Config initial, pending;
Credentials candidate;
String apPassword, apiToken;
uint32_t started, connectingSince;
enum class Phase { Idle, Ready, Connecting, Finished };
Phase phase = Phase::Idle;

String randomSecret(size_t bytes) {
  String value;
  if (!value.reserve(bytes * 2)) return "";
  constexpr char hex[] = "0123456789abcdef";
  for (size_t i = 0; i < bytes; ++i) {
    const uint8_t byte = static_cast<uint8_t>(esp_random());
    value += hex[byte >> 4];
    value += hex[byte & 15];
  }
  return value;
}
void headers() {
  server->sendHeader("Cache-Control", "no-store");
  server->sendHeader("X-Content-Type-Options", "nosniff");
  server->sendHeader("X-Frame-Options", "DENY");
  server->sendHeader("Content-Security-Policy", "default-src 'none'; style-src 'self'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'");
}
void reply(int status, const char* key) {
  size_t count;
  const auto* language = Language::resolve(initial.webLanguage, count);
  String result;
  for (size_t i = 0; i < count; ++i)
    if (!strcmp(language[i].name, key)) { result = language[i].value; break; }
  headers();
  server->send(status, "text/plain; charset=utf-8", result);
}
bool localRequest() {
  return server->client().localIP() == WiFi.softAPIP();
}
void page() {
  if (!localRequest()) { server->send(403); return; }
  if (phase != Phase::Ready) { reply(409, "lang.setup_connecting"); return; }
  const Template::Variable variables[] = {{"device_name", initial.deviceName}, {"locale", initial.webLanguage}};
  size_t count;
  const auto* language = Language::resolve(initial.webLanguage, count);
  String html;
  if (!language || !Template::render(reinterpret_cast<const char*>(WebAssets::setupTemplate),
      variables, sizeof(variables)/sizeof(variables[0]), html, language, count)) {
    reply(500, "lang.setup_failed"); return;
  }
  headers();
  server->send(200, "text/html; charset=utf-8", html);
}
void submit() {
  if (!localRequest()) { server->send(403); return; }
  if (phase != Phase::Ready) { reply(409, "lang.setup_connecting"); return; }
  // Require the browser's same-origin form submission.
  const String origin = server->header("Origin");
  const String expected = String("http://") + WiFi.softAPIP().toString() +
    (initial.httpPort == 80 ? String("") : String(":") + initial.httpPort);
  if (origin != expected) { server->send(403); return; }
  pending = initial;
  pending.deviceName = server->arg("device_name");
  pending.webLanguage = server->arg("locale");
  candidate.wifiSsid = server->arg("wifi_ssid");
  candidate.wifiPassword = server->arg("wifi_password");
  candidate.httpToken = apiToken;
  if (!validateConfig(pending) || candidate.wifiSsid.isEmpty() ||
      candidate.wifiSsid.length() > 32 || candidate.wifiPassword.length() > 64) {
    reply(400, "lang.setup_invalid"); return;
  }
  phase = Phase::Connecting;
  connectingSince = millis();
  reply(202, "lang.setup_connecting");
  WiFi.mode(WIFI_AP_STA);
  WiFi.begin(candidate.wifiSsid.c_str(), candidate.wifiPassword.c_str());
}
void stop() {
  if (server) server->stop();
  WiFi.mode(WIFI_OFF);
  phase = Phase::Finished;
}
}
bool Provisioning::begin(const Config& config, const Credentials& credentials) {
  initial = config;
  candidate = credentials;
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  apPassword = randomSecret(16);
  apiToken = randomSecret(AuthPolicy::minTokenLength);
  if (apPassword.length() != 32 || !AuthPolicy::validToken(apiToken) ||
      !WiFi.softAP(deviceId().c_str(), apPassword.c_str())) { stop(); return false; }
  server.reset(new WebServer(config.httpPort));
  const char* headersToCollect[] = {"Origin"};
  server->collectHeaders(headersToCollect, 1);
  server->on("/assets/css/style.css", HTTP_GET, [] {
    if (!localRequest()) { server->send(403); return; }
    for (const auto& asset : WebAssets::assets) {
      if (!strcmp(asset.route, "/assets/css/style.css")) {
        headers();
        server->send_P(200, asset.mime, reinterpret_cast<const char*>(asset.data), asset.length);
        return;
      }
    }
    server->send(404);
  });
  server->on("/", HTTP_GET, page);
  server->on("/", HTTP_POST, submit);
  server->begin();
  started = millis();
  phase = Phase::Ready;
  Serial.printf("[Setup] SSID: %s\n[Setup] Wi-Fi password: %s\n[Setup] API token: %s\n[Setup] URL: http://%s:%u/\n",
    deviceId().c_str(), apPassword.c_str(), apiToken.c_str(), WiFi.softAPIP().toString().c_str(), config.httpPort);
  return true;
}
void Provisioning::tick() {
  if (phase != Phase::Ready && phase != Phase::Connecting) return;
  if (millis() - started >= initial.setupTimeoutMs) { stop(); return; }
  server->handleClient();
  if (phase != Phase::Connecting) return;
  if (WiFi.status() == WL_CONNECTED) {
    if (complete(pending, candidate)) {
      Serial.println("[Setup] Complete");
      stop();
      ESP.restart();
    } else {
      Serial.println("[Setup] Storage failure; restart required");
      stop();
    }
  } else if (millis() - connectingSince >= initial.wifiTimeoutMs) {
    WiFi.disconnect();
    WiFi.mode(WIFI_AP);
    phase = Phase::Ready;
    Serial.println("[Setup] Wi-Fi connection failed; retry setup");
  }
}
