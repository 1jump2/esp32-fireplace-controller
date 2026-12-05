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

bool validateCredentials(const Credentials& credentials);
bool loadCredentials(Credentials& credentials);
bool saveCredentials(const Credentials& credentials);
bool clearCredentials();

namespace AuthPolicy {
constexpr size_t minTokenLength = 32;
constexpr size_t maxTokenLength = 128;
inline bool validToken(const String& token) {
  return token.length() >= minTokenLength && token.length() <= maxTokenLength;
}
}
