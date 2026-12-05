#pragma once
#include "../config/config.h"
namespace Web {
bool renderSettings(const Config& stored, const String& activeLocale, String& html);
}
