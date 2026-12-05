#pragma once
#include "../protocols/commands.h"
#include "../radio/radio.h"

enum class CommandError { None, Unsupported, RadioFailure };
struct CommandResult {
  CommandError error;
  Rf::Result radio;
  bool ok() const { return error == CommandError::None; }
};
namespace Controller {
bool supports(Command command);
CommandResult execute(Command command);
}
