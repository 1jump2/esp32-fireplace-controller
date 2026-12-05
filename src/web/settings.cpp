#include "settings.h"
#include "template.h"
#include "language.h"
#include "web_assets.generated.h"

bool Web::renderSettings(const Config& stored, const String& activeLocale, String& html) {
  const Template::Variable variables[] = {
    {"device_name", stored.deviceName}, {"locale", stored.webLanguage}
  };
  size_t count = 0;
  const auto* language = Language::resolve(activeLocale, count);
  return language && Template::render(reinterpret_cast<const char*>(WebAssets::settingsTemplate),
    variables, sizeof(variables) / sizeof(variables[0]), html, language, count);
}
