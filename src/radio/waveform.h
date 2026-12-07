#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Waveform {
// Signed runs describe the output level and duration. Consecutive runs of
// the same level are legal (the RMT encoder already splits long runs).
// Preserve every recorded duration; do not infer missing edges or trim data.
inline bool valid(const int32_t* runs, size_t count, uint32_t durationUs,
                  size_t maxCount, uint32_t maxDurationUs) {
  if (!runs || count < 2 || count > maxCount || !durationUs || durationUs > maxDurationUs)
    return false;
  uint32_t sum = 0;
  for (size_t i = 0; i < count; ++i) {
    const uint32_t length = runs[i] < 0
      ? static_cast<uint32_t>(-static_cast<int64_t>(runs[i]))
      : static_cast<uint32_t>(runs[i]);
    if (!length || length > durationUs - sum) return false;
    sum += length;
  }
  return sum == durationUs;
}
}
