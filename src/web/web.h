#pragma once
#include <WebServer.h>
namespace Web {
struct PageSettings {
  String deviceName;
  String locale;
  String apiBase;
  uint32_t pollMs;
  uint32_t requestTimeoutMs;
  size_t minTokenLength;
  size_t maxTokenLength;
  String accessToken;
};
using AssetAccess = bool (*)();
void registerAssets(WebServer& server, AssetAccess allowed = nullptr);
void registerRoutes(WebServer& server, const PageSettings& settings);
}
