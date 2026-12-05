#include "mqtt.h"
#include "../wifi/wifi.h"
#include "../../core/controller.h"
#include "../../state/state.h"
#include "../../profiles/profiles.h"
#include <WiFi.h>
#include <PubSubClient.h>

namespace {
WiFiClient transport;
PubSubClient client(transport);
String host, username, password, identity, root;
String commandTopic, availabilityTopic;
uint32_t retryMs, lastAttempt;
bool attempted = false, enabled = false;

bool publish(const char* suffix, const char* value, bool retained) {
  if (!client.connected()) return false;
  const String topic = root + suffix;
  return client.publish(topic.c_str(), value, retained);
}
void callback(char* topic, byte* payload, unsigned int length) {
  if (commandTopic != topic) return;
  // PubSubClient does not expose the MQTT retained flag. Never execute
  // inbound commands until a transport with retained-message rejection exists.
  (void)payload;
  (void)length;
  publish("/result", "{\"error\":\"mqtt_control_disabled\"}", false);
}
void publishCapabilities() {
  const auto& profile = activeProfile();
  String json = "[";
  for (size_t i = 0; i < profile.commandCount; ++i) {
    if (i) json += ',';
    json += '"'; json += commandName(profile.commands[i].command); json += '"';
  }
  json += ']';
  publish("/capabilities", json.c_str(), true);
}
}
void Mqtt::begin(const Config& config, const Credentials& credentials) {
  host = config.mqttHost;
  username = credentials.mqttUsername;
  password = credentials.mqttPassword;
  identity = deviceId();
  root = config.mqttTopicPrefix;
  while (root.endsWith("/")) root.remove(root.length() - 1);
  root += "/" + identity;
  commandTopic = root + "/cmnd";
  availabilityTopic = root + "/availability";
  retryMs = config.mqttRetryMs;
  enabled = host.length() && username.length() && password.length();
  attempted = false;
  client.setServer(host.c_str(), config.mqttPort);
  client.setCallback(callback);
  client.setSocketTimeout(2);
  client.setBufferSize(512);
}
void Mqtt::publishState() {
  const auto& state = State::current();
  publish("/state", State::name(state.observed), true);
  publish("/requested", State::name(state.requested), true);
  publish("/transmitted", State::name(state.transmitted), true);
  publish("/heating", State::name(state.heating), true);
}
void Mqtt::tick() {
  if (!enabled || !Wifi::connected()) return;
  if (client.connected()) { client.loop(); return; }
  const uint32_t now = millis();
  if (attempted && now - lastAttempt < retryMs) return;
  attempted = true;
  const bool ok = client.connect(identity.c_str(), username.c_str(), password.c_str(),
      availabilityTopic.c_str(), 0, true, "offline");
  lastAttempt = millis();
  if (!ok) return;
  publish("/availability", "online", true);
  publishCapabilities();
  publishState();
  // No command subscription until safe inbound delivery is supported.
}
const char* Mqtt::status() {
  if (!enabled) return "disabled";
  return client.connected() ? "connected" : "disconnected";
}
