#pragma once
#include "../../config/config.h"
#include "../../config/credentials.h"
#include <WebServer.h>

namespace Http {
using PageHandler = String (*)();
void begin(const Config& config, const Credentials& credentials, PageHandler page);
void tick();
}
