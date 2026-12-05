#pragma once
#include "../../config/config.h"
#include "../../config/credentials.h"

namespace Wifi {
void begin(const Config& config, const Credentials& credentials);
void tick();
bool connected();
const char* status();
}
