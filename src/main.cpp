#include <Arduino.h>
#include <WiFi.h>
#include <cc1101.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <WebServer.h>
#include <secrets.h>
#include "profiles/profiles.h"
#include "core/controller.h"
#include "state/state.h"
#include "diagnostics/diagnostics.h"
#include "network/wifi/wifi.h"
#include "network/mqtt/mqtt.h"
#include "HardwareSerial.h"

using namespace CC1101;

// ------------ USER CONFIG ------------

Config config;
Credentials credentials;

WebServer server(80);

// -------------------- WEB SERVER HANDLERS --------------------

String html_page() {
  String state = State::name(State::current().observed);

  String html = F(
    "<!DOCTYPE html><html><head>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'/>"
    "<title>Fireplace Controller</title>"
    "<style>"
    "body{font-family:sans-serif;background:#111;color:#eee;text-align:center;padding:2rem;}"
    "button{font-size:1.2rem;padding:0.7rem 1.5rem;margin:0.5rem;border-radius:0.5rem;border:none;cursor:pointer;}"
    ".on{background:#2ecc71;color:#000;}"
    ".off{background:#e74c3c;color:#000;}"
    ".state{margin-top:1rem;font-size:1.1rem;}"
    "</style>"
    "</head><body>"
    "<h1>Fireplace Controller</h1>"
    "<div>"
    "<button class='on' onclick=\"fetch('/on')\">ON</button>"
    "<button class='off' onclick=\"fetch('/off')\">OFF</button>"
    "</div>"
  );

  // SOUND / FLAME (only include if supported in profilez)
  html += F("<div>");
  if (Controller::supports(Command::Sound)) {
    html += F("<button class='sound' onclick=\"fetch('/sound')\">SOUND</button>");
  }
  if (Controller::supports(Command::Flame)) {
    html += F("<button class='flame' onclick=\"fetch('/flame')\">FLAME</button>");
  }
  html += F("</div>");

  html += F("<div>");
  if (Controller::supports(Command::Left))  html += F("<button class='left' onclick=\"fetch('/left')\">LEFT</button>");
  if (Controller::supports(Command::Right)) html += F("<button class='right' onclick=\"fetch('/right')\">RIGHT</button>");
  html += F("</div>");

  html += F("<div>");
  if (Controller::supports(Command::Plus))  html += F("<button class='plus' onclick=\"fetch('/plus')\">PLUS</button>");
  if (Controller::supports(Command::Minus)) html += F("<button class='minus' onclick=\"fetch('/minus')\">MINUS</button>");
  html += F("</div>");

  html += F(
    "<div class='state'>Current state: <span id='st'></span></div>"
    "<script>"
    "async function updateState(){"
      "let r = await fetch('/state');"
      "let j = await r.json();"
      "document.getElementById('st').innerText = j.state;"
    "}"
    "updateState();"
    "setInterval(updateState, 3000);"
    "</script>"
    "</body></html>"
  );

  return html;
}

void handleRoot() {
  server.send(200, "text/html", html_page());
}

void handleCommand(Command command) {
  const auto result = Controller::execute(command);
  if (!result.ok()) {
    server.send(result.error == CommandError::Unsupported ? 400 : 503,
                "application/json", "{\"error\":\"command_failed\"}");
    return;
  }
  Mqtt::publishState();
  server.send(200, "application/json",
              String("{\"result\":\"") + commandName(command) + "\",\"transmitted\":true}");
}

void handleState() {
  const auto& state = State::current();
  String json = String("{\"state\":\"") + State::name(state.observed)
      + "\",\"requested\":\"" + State::name(state.requested)
      + "\",\"transmitted\":\"" + State::name(state.transmitted)
      + "\",\"heating\":\"" + State::name(state.heating) + "\"}";
  server.send(200, "application/json", json);
}

bool decode_irange_remote(const uint8_t* data, size_t len, char* out, size_t out_len) {
  (void)data; (void)len;
  if (out && out_len) out[0] = '\0';
  return false;
}

bool decode_non_irange_remote(const uint8_t* data, size_t len, char* out, size_t out_len) {
  (void)data; (void)len;
  if (out && out_len) out[0] = '\0';
  return false;
}

// -------------------- ARDUINO SETUP / LOOP --------------------

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println(F("\n=== ESP32 Fireplace Controller ==="));

  if (!loadConfig(config)) Serial.println("[Config] Using defaults");
  if (!loadCredentials(credentials)) Serial.println("[Config] Credentials unavailable");
  // Temporary compatibility with existing local secrets.h installations.
  if (!credentials.wifiSsid.length() && strlen(WIFI_SSID)) {
    credentials.wifiSsid = WIFI_SSID;
    credentials.wifiPassword = WIFI_PASSWORD;
  }
  Wifi::begin(config, credentials);

  // Web server routes
  server.on("/", HTTP_GET, handleRoot);
  server.on("/on", HTTP_GET, [] { handleCommand(Command::On); });
  server.on("/off", HTTP_GET, [] { handleCommand(Command::Off); });
  server.on("/flame", HTTP_GET, [] { handleCommand(Command::Flame); });
  server.on("/sound", HTTP_GET, [] { handleCommand(Command::Sound); });
  server.on("/left", HTTP_GET, [] { handleCommand(Command::Left); });
  server.on("/right", HTTP_GET, [] { handleCommand(Command::Right); });
  server.on("/plus", HTTP_GET, [] { handleCommand(Command::Plus); });
  server.on("/minus", HTTP_GET, [] { handleCommand(Command::Minus); });
  server.on("/state", HTTP_GET, handleState);
  server.begin();
  Serial.println(F("[HTTP] Web server started on port 80."));

  if (!config.mqttHost.length() && strlen(MQTT_HOST)) {
    config.mqttHost = MQTT_HOST;
    credentials.mqttUsername = MQTT_USER;
    credentials.mqttPassword = MQTT_PASSWORD;
  }
  Mqtt::begin(config, credentials);
  if (!Rf::begin(activeProfile().radio)) {
    Serial.println(F("[RF] Initialisation failed"));
  }
  Serial.println(activeProfile().name);
  Diagnostics::print();
}

void loop() {
  Wifi::tick();

  Mqtt::tick();

  server.handleClient();
  // Local USB serial diagnostics; no RF transmission is triggered.
  while (Serial.available() > 0) {
    if (Serial.read() == '?') Diagnostics::print();
  }


}

