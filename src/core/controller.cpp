#include "controller.h"
#include "../diagnostics/diagnostics.h"
#include "../profiles/profiles.h"
#include "../state/state.h"

bool Controller::supports(Command command) {
  return findCommand(activeProfile(), command) != nullptr;
}
CommandResult Controller::execute(Command command) {
  const auto* payload = findCommand(activeProfile(), command);
  CommandResult result = {CommandError::Unsupported, {Rf::Error::InvalidPayload, static_cast<CC1101::Status>(0)}};
  if (payload) {
    State::recordRequest(command);
    result.radio = Rf::transmit(payload->bytes, payload->length);
    result.error = result.radio.ok() ? CommandError::None : CommandError::RadioFailure;
    if (result.ok()) State::recordTransmission(command);
  }
  Diagnostics::recordCommand(command, result);
  return result;
}
