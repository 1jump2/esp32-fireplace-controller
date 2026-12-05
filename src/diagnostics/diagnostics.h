#pragma once
#include <Arduino.h>
#include "../core/controller.h"

namespace Diagnostics {
void recordCommand(Command command, const CommandResult& result);
void recordRadioError(const char* operation, CC1101::Status status);
String snapshot();
void print();
}
