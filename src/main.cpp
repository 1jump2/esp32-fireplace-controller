#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <cc1101.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <WebServer.h>
#include <secrets.h>
#include <mqtt.h>
#include "profiles/profiles.h"
#include "core/controller.h"
#include "state/state.h"
#include "diagnostics/diagnostics.h"
#include "network/wifi/wifi.h"
#include "HardwareSerial.h"

using namespace CC1101;

// ------------ USER CONFIG ------------

Config config;
Credentials credentials;

// MQTT broker
bool mqtt_enabled = false;
const uint16_t MQTT_PORT   = 1883;
const char* MQTT_CLIENT_ID = "esp32_fireplace_1";
const unsigned int MQTT_MAX_RETRIES = 5;


// -------------------- NETWORK OBJECTS --------------------

WiFiClient espClient;
PubSubClient mqttClient(espClient);
WebServer server(80);

// -------------------- HELPERS --------------------

void publish_state(const char* state) {
  Serial.print(F("[MQTT] Publishing state: "));
  Serial.println(state);
  mqttClient.publish(MQTT_STATE_TOPIC, state, true);  // retained
}

// HA MQTT Discovery payload for a single switch
void publish_ha_discovery() {
  Serial.println(F("[MQTT] Publishing Home Assistant discovery config..."));
  mqttClient.publish(HA_DISCOVERY_TOPIC, discovery_payload, true);
  mqttClient.publish(HA_DISCOVERY_LEFT_TOPIC , left_payload_discovery, true);
  mqttClient.publish(HA_DISCOVERY_RIGHT_TOPIC , right_payload_discovery, true);
  mqttClient.publish(HA_DISCOVERY_FLAME_EFFECT_TOPIC , flame_effect_payload_discovery, true);
  mqttClient.publish(HA_DISCOVERY_PLUS_TOPIC , plus_payload_discovery, true);
  mqttClient.publish(HA_DISCOVERY_MINUS_TOPIC , minus_payload_discovery, true);

  if (Controller::supports(Command::Sound)) {
    mqttClient.publish(HA_DISCOVERY_MINUS_TOPIC , sound_payload_discovery, true);
  }

  Serial.println(F("[MQTT] Published discovery event."));
}

void connect_mqtt() {
  mqttClient.setServer(MQTT_HOST, MQTT_PORT);
  int tries = 0;
  while (!mqttClient.connected() && tries < MQTT_MAX_RETRIES) {
    Serial.print(F("[MQTT] Connecting to broker... "));
    bool ok;
    if (strlen(MQTT_USER) > 0) {
      ok = mqttClient.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD);
    } else {
      ok = mqttClient.connect(MQTT_CLIENT_ID);
    }

    if (ok) {
      Serial.println(F("connected."));
      // Subscribe to command topic
      mqttClient.subscribe(MQTT_CMND_TOPIC);
      Serial.print(F("[MQTT] Subscribed to ")); Serial.println(MQTT_CMND_TOPIC);

      // Publish discovery config
      publish_ha_discovery();

      // Publish current state
      publish_state(State::name(State::current().observed));
    } else {
      Serial.print(F("failed, rc="));
      Serial.println(mqttClient.state());
      delay(2000);
      tries++;
    }
  }
}

void mqtt_callback(char* topic, byte* payload, unsigned int length) {
  String topicStr(topic);
  String msg;
  msg.reserve(length);

  for (unsigned int i = 0; i < length; i++) {
    msg += static_cast<char>(payload[i]);
  }
  msg.trim();
  msg.toUpperCase();

  Serial.print(F("[MQTT] Message on "));
  Serial.print(topicStr);
  Serial.print(F(": '"));
  Serial.print(msg);
  Serial.println('\'');

  if (topicStr == MQTT_CMND_TOPIC) {
    Command command;
    if (!parseCommand(msg.c_str(), command)) {
      Serial.println(F("[MQTT] Unknown command"));
      return;
    }
    const auto result = Controller::execute(command);
    if (result.ok()) publish_state(State::name(State::current().observed));
    else Serial.println(F("[MQTT] Command failed"));
  }
}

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
  publish_state(State::name(State::current().observed));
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

  if (strlen(MQTT_HOST) > 0) {
    mqtt_enabled = true;
  }

  if (mqtt_enabled) {
    mqttClient.setCallback(mqtt_callback);
  }
  if (!Rf::begin(activeProfile().radio)) {
    Serial.println(F("[RF] Initialisation failed"));
  }
  Serial.println(activeProfile().name);
  Diagnostics::print();
}

void loop() {
  Wifi::tick();

  if (Wifi::connected() && mqtt_enabled && !mqttClient.connected()) {
    connect_mqtt();
  }

  if (Wifi::connected() && mqtt_enabled && mqttClient.connected()) {
    mqttClient.loop();
  }

  server.handleClient();
  // Local USB serial diagnostics; no RF transmission is triggered.
  while (Serial.available() > 0) {
    if (Serial.read() == '?') Diagnostics::print();
  }


}

