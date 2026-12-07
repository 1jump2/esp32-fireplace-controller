#include "state.h"

namespace {
FireplaceState state;
void updatePower(PowerState& value, Command command) {
  if (command == Command::On) value = PowerState::On;
  if (command == Command::Off) value = PowerState::Off;
}
}
const FireplaceState& State::current() { return state; }
void State::recordRequest(Command command) { updatePower(state.requested, command); }
void State::recordTransmission(Command command) {
  updatePower(state.transmitted, command);
  // Transmission does not establish appliance acknowledgement.
  state.observed = PowerState::Unknown;
  state.heating = PowerState::Unknown;
}
void State::recordRawTransmission() { state = FireplaceState{}; }
const char* State::name(PowerState value) {
  switch (value) {
    case PowerState::On: return "ON";
    case PowerState::Off: return "OFF";
    default: return "UNKNOWN";
  }
}
