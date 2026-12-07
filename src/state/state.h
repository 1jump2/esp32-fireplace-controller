#pragma once
#include "../protocols/commands.h"

enum class PowerState { Unknown, Off, On };
struct FireplaceState {
  PowerState requested = PowerState::Unknown;
  PowerState transmitted = PowerState::Unknown;
  PowerState observed = PowerState::Unknown;
  PowerState heating = PowerState::Unknown;
};
namespace State {
const FireplaceState& current();
void recordRequest(Command command);
void recordTransmission(Command command);
void recordRawTransmission();
const char* name(PowerState state);
}
