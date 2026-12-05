#include "commands.h"
#include <string.h>

namespace {
struct Name { Command command; const char* name; };
constexpr Name names[] = {
  {Command::On, "ON"},
  {Command::Off, "OFF"},
  {Command::Flame, "FLAME"},
  {Command::Sound, "SOUND"},
  {Command::Left, "LEFT"},
  {Command::Right, "RIGHT"},
  {Command::Plus, "PLUS"},
  {Command::Minus, "MINUS"}
};
}
const char* commandName(Command command) {
  for (const auto& entry : names) if (entry.command == command) return entry.name;
  return nullptr;
}
bool parseCommand(const char* name, Command& command) {
  if (!name) return false;
  for (const auto& entry : names) {
    if (strcmp(entry.name, name) == 0) { command = entry.command; return true; }
  }
  return false;
}
