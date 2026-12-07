#include "web.h"
#include "web_assets.generated.h"
#include "template.h"
#include "language.h"

namespace {
void headers(WebServer& server) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("X-Frame-Options", "DENY");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("Content-Security-Policy", "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; form-action 'none'; frame-ancestors 'none'; base-uri 'none'");
}
void serve(WebServer& server, const WebAssets::Asset& asset) {
  headers(server);
  server.send_P(200, asset.mime, reinterpret_cast<const char*>(asset.data), asset.length);
}
}
void Web::registerRoutes(WebServer& server, const PageSettings& settings) {
  server.on("/", HTTP_GET, [&server, settings] {
    const Template::Variable variables[] = {
      {"device_name", settings.deviceName}, {"api_base", settings.apiBase},
      {"poll_ms", String(settings.pollMs)}, {"request_timeout_ms", String(settings.requestTimeoutMs)},
      {"access_token", settings.accessToken},
      {"min_token_length", String(settings.minTokenLength)}, {"max_token_length", String(settings.maxTokenLength)}
    };
    size_t languageCount = 0;
    const auto* language = Language::resolve(settings.locale, languageCount);
    String page;
    headers(server);
    if (!language) { server.send(503, "text/plain", ""); return; }
    if (!Template::render(reinterpret_cast<const char*>(WebAssets::indexTemplate),
                          variables, sizeof(variables) / sizeof(variables[0]), page, language, languageCount)) {
      String error;
      Template::render("{{lang.page_unavailable}}", nullptr, 0, error, language, languageCount);
      server.send(500, "text/plain; charset=utf-8", error);
      return;
    }
    server.send(200, "text/html; charset=utf-8", page);
  });
  registerAssets(server);
}
void Web::registerAssets(WebServer& server, AssetAccess allowed) {
  for (const auto& asset : WebAssets::assets) {
    const auto* entry = &asset;
    server.on(asset.route, HTTP_GET, [&server, entry, allowed] {
      if (allowed && !allowed()) { server.send(403); return; }
      serve(server, *entry);
    });
  }
}
