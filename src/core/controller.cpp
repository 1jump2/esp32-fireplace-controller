#include "controller.h"
#include "../profiles/profiles.h"
#include "../state/state.h"

bool Controller::supports(Command command) {
  return findCommand(activeProfile(), command) != nullptr;
}
CommandResult Controller::execute(Command command) {
  const auto* payload = findCommand(activeProfile(), command);
  if (!payload) return {CommandError::Unsupported, {Rf::Error::InvalidPayload, static_cast<CC1101::Status>(0)}};
  State::recordRequest(command);
  const auto result = Rf::transmit(payload->bytes, payload->length);
  if (!result.ok()) return {CommandError::RadioFailure, result};
  State::recordTransmission(command);
  return {CommandError::None, result};
}
