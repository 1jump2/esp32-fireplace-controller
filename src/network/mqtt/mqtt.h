#pragma once
#include "../../config/config.h"
#include "../../config/credentials.h"

namespace Mqtt {
void begin(const Config& config, const Credentials& credentials);
void tick();
void publishState();
const char* status();
}
