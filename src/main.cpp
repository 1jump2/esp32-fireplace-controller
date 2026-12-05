#include <Arduino.h>
#include <WiFi.h>
#include <cc1101.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <secrets.h>
#include "profiles/profiles.h"
#include "core/controller.h"
#include "state/state.h"
#include "diagnostics/diagnostics.h"
#include "network/wifi/wifi.h"
#include "network/mqtt/mqtt.h"
#include "network/http/http.h"
#include "HardwareSerial.h"

using namespace CC1101;

// ------------ USER CONFIG ------------

Config config;
Credentials credentials;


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

  Http::begin(config, credentials, html_page);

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

  Http::tick();
  // Local USB serial diagnostics; no RF transmission is triggered.
  while (Serial.available() > 0) {
    if (Serial.read() == '?') Diagnostics::print();
  }


}

