#include "language.h"
#include "web_languages.generated.h"

const Template::Variable* Language::resolve(const String& locale, size_t& count) {
  count = 0;
  for (const auto& catalogue : WebLanguages::catalogues) {
    if (locale == catalogue.locale) {
      count = catalogue.count;
      return catalogue.entries;
    }
  }
  return nullptr;
}
bool Language::available(const String& locale) {
  size_t count;
  return resolve(locale, count) != nullptr;
}
