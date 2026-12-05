#pragma once
#include <Arduino.h>

// Private data. Never log or expose through ordinary configuration APIs.
struct Credentials {
  String wifiSsid;
  String wifiPassword;
  String mqttUsername;
  String mqttPassword;
  String httpToken;
};

bool loadCredentials(Credentials& credentials);
bool saveCredentials(const Credentials& credentials);
bool clearCredentials();
