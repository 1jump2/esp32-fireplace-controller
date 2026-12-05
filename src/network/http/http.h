#pragma once
#include "../../config/config.h"
#include "../../config/credentials.h"
#include <WebServer.h>

namespace Http {
void begin(const Config& config, const Credentials& credentials);
void tick();
}
