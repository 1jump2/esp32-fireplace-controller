#include "web.h"
#include "web_assets.generated.h"

namespace {
void serve(WebServer& server, const char* mime, const char* data) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("X-Frame-Options", "DENY");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("Content-Security-Policy", "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; form-action 'none'; frame-ancestors 'none'; base-uri 'none'");
  server.send_P(200, mime, data);
}
}
void Web::registerRoutes(WebServer& server) {
  server.on("/", HTTP_GET, [&server] { serve(server, "text/html; charset=utf-8", WebAssets::index); });
  server.on("/assets/css/style.css", HTTP_GET, [&server] { serve(server, "text/css; charset=utf-8", WebAssets::style); });
  server.on("/assets/js/app.js", HTTP_GET, [&server] { serve(server, "application/javascript; charset=utf-8", WebAssets::app); });
}
