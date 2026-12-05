#pragma once
#include "../config/config.h"
#include "../config/credentials.h"
namespace Web {
bool renderSettings(const Config& stored, const Credentials& credentials, const String& activeLocale, String& html);
}
