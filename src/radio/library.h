#pragma once
#include "radio.h"
#include <Arduino.h>

namespace RfLibrary {
constexpr uint16_t initialSlots = 12;
// Bound metadata and resource usage, not the original remote layout.
constexpr uint16_t maxSlots = 256;
constexpr size_t maxNameBytes = 64;
enum class Error { None, Unavailable, Busy, Invalid, InvalidSignalConfig, InvalidWaveform, Empty, Conflict, Storage, Radio };
struct Result {
  Error error = Error::None;
  Rf::Result radio{Rf::Error::None, CC1101::STATUS_OK};
  bool ok() const { return error == Error::None; }
};
struct Slot {
  bool saved = false;
  bool damaged = false;
  String name;
  uint32_t revision = 0;
  uint32_t count = 0;
  uint32_t durationUs = 0;
};
bool begin();
bool ready();
uint16_t slotCount();
Slot inspect(uint16_t slot);
Result expand();
Result save(uint16_t slot, uint32_t captureId, bool replace);
Result rename(uint16_t slot, const String& name);
Result clear(uint16_t slot);
Result replay(uint16_t slot, uint32_t revision);
}
