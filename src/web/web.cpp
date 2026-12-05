#include "web.h"
#include "web_assets.generated.h"

namespace {
void serve(WebServer& server, const WebAssets::Asset& asset) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("X-Frame-Options", "DENY");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("Content-Security-Policy", "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; form-action 'none'; frame-ancestors 'none'; base-uri 'none'");
  server.send_P(200, asset.mime, reinterpret_cast<const char*>(asset.data), asset.length);
}
}
void Web::registerRoutes(WebServer& server) {
  for (const auto& asset : WebAssets::assets) {
    const auto* entry = &asset;
    server.on(asset.route, HTTP_GET, [&server, entry] { serve(server, *entry); });
  }
}
