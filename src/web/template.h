#pragma once
#include <Arduino.h>
namespace Template {
struct Variable { const char* name; String value; };
bool render(const char* source, const Variable* variables, size_t count, String& output, const Variable* language = nullptr, size_t languageCount = 0);
}
