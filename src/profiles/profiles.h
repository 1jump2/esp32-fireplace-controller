#pragma once
#include "../radio/radio.h"
#include "../protocols/commands.h"

struct RemoteControlProfile {
  const char* id;
  const char* name;
  RadioConfig radio;
  const CommandPayload* commands;
  size_t commandCount;
};
const RemoteControlProfile& activeProfile();
const RemoteControlProfile* findProfile(const char* id);
const CommandPayload* findCommand(const RemoteControlProfile& profile, Command command);
