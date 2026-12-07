#pragma once
#include "radio.h"
#include <Arduino.h>

namespace RfLibrary {
constexpr uint16_t initialSlots = 12;
// Bound metadata and resource usage, not the original remote layout.
constexpr uint16_t maxSlots = 256;
// Shared resource ceiling for direct and child signals, not a per-button limit.
constexpr uint16_t maxRecords = 256;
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
// child=0 addresses the original direct signal and preserves existing files.
Slot inspect(uint16_t slot, uint32_t child = 0);
using Visitor = bool (*)(uint16_t slot, uint32_t child, const Slot& record, void* context);
bool visit(Visitor visitor, void* context);
Result expand();
Result save(uint16_t slot, uint32_t captureId, bool replace, uint32_t child = 0);
Result addChild(uint16_t slot, uint32_t captureId, const String& name);
Result rename(uint16_t slot, const String& name, uint32_t child = 0);
Result clear(uint16_t slot, uint32_t child = 0);
Result replay(uint16_t slot, uint32_t revision, uint32_t child = 0);
}
