#pragma once
#include <stddef.h>
#include <stdint.h>

enum class Command { On, Off, Flame, Sound, Left, Right, Plus, Minus };
struct CommandPayload {
  Command command;
  uint8_t* bytes;
  size_t length;
};
const char* commandName(Command command);
bool parseCommand(const char* name, Command& command);
