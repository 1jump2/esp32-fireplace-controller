#pragma once
#include <Arduino.h>

struct Config {
  String deviceName = "Fireplace Controller";
  String mqttHost;
  uint16_t mqttPort = 1883;
  String mqttTopicPrefix = "home/fireplace";
  uint8_t mqttMaxRetries = 5;
  uint32_t mqttRetryMs = 2000;
  uint32_t wifiTimeoutMs = 30000;
  uint32_t wifiRetryMs = 500;
  uint16_t httpPort = 80;
  uint32_t recoveryWindowMs = 5000;
  uint32_t setupTimeoutMs = 600000;
  String webLanguage = "en";
  uint32_t webPollMs = 3000;
  uint32_t webRequestTimeoutMs = 10000;
};

bool validateConfig(const Config& config);
bool loadConfig(Config& config);
bool saveConfig(const Config& config);
String deviceId();
