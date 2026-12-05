#include "profiles.h"
#include <string.h>

const RemoteControlProfile& irangeProfile();
const RemoteControlProfile& non_irangeProfile();

namespace {
using ProfileProvider = const RemoteControlProfile& (*)();
const ProfileProvider providers[] = {irangeProfile, non_irangeProfile};
}
const RemoteControlProfile* findProfile(const char* id) {
  if (!id) return nullptr;
  for (auto provider : providers) {
    const auto& profile = provider();
    if (strcmp(profile.id, id) == 0) return &profile;
  }
  return nullptr;
}
const RemoteControlProfile& activeProfile() {
#if defined(REMOTE_PROFILE_IRANGE) && !defined(REMOTE_PROFILE_NON_IRANGE)
  return irangeProfile();
#elif defined(REMOTE_PROFILE_NON_IRANGE) && !defined(REMOTE_PROFILE_IRANGE)
  return non_irangeProfile();
#else
#error "Select exactly one remote profile"
#endif
}
const CommandPayload* findCommand(const RemoteControlProfile& profile, Command command) {
  for (size_t i = 0; i < profile.commandCount; ++i) {
    const auto& entry = profile.commands[i];
    if (entry.command == command) return &entry;
  }
  return nullptr;
}
