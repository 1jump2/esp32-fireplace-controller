#include "template.h"
namespace {
bool appendEscaped(String& output, const String& value) {
  for (size_t i = 0; i < value.length(); ++i) {
    switch (value[i]) {
      case '&': if (!output.concat("&amp;")) return false; break;
      case '<': if (!output.concat("&lt;")) return false; break;
      case '>': if (!output.concat("&gt;")) return false; break;
      case '"': if (!output.concat("&quot;")) return false; break;
      case '\'': if (!output.concat("&#39;")) return false; break;
      default: if (!output.concat(value[i])) return false;
    }
  }
  return true;
}
}
bool Template::render(const char* source, const Variable* variables, size_t count, String& output, const Variable* language, size_t languageCount) {
  output = "";
  while (*source) {
    if (source[0] != '{' || source[1] != '{') {
      if (!output.concat(*source++)) return false;
      continue;
    }
    source += 2;
    const char* end = strstr(source, "}}");
    if (!end) return false;
    bool found = false;
    for (size_t i = 0; i < count + languageCount; ++i) {
      const auto& variable = i < count ? variables[i] : language[i - count];
      const size_t length = strlen(variable.name);
      if (length == static_cast<size_t>(end - source) && !strncmp(source, variable.name, length)) {
        if (!appendEscaped(output, variable.value)) return false;
        found = true;
        break;
      }
    }
    if (!found) return false;
    source = end + 2;
  }
  return true;
}
