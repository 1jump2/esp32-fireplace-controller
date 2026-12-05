#pragma once
#include "template.h"
namespace Language {
const Template::Variable* resolve(const String& locale, size_t& count);
bool available(const String& locale);
}
