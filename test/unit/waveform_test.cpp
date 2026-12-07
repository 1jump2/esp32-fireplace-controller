#include "../../src/radio/waveform.h"
#include <cassert>
#include <climits>
int main() {
  const int32_t alternating[] = {350,-370,750,-370};
  const int32_t sameLevel[] = {350,750,-370,-370};
  const int32_t zero[] = {350,0,-370};
  const int32_t huge[] = {INT32_MIN,350};
  assert(Waveform::valid(alternating,4,1840,4096,2000000));
  assert(Waveform::valid(sameLevel,4,1840,4096,2000000));
  assert(!Waveform::valid(alternating,4,1839,4096,2000000));
  assert(!Waveform::valid(alternating,4,1841,4096,2000000));
  assert(!Waveform::valid(zero,3,720,4096,2000000));
  assert(!Waveform::valid(huge,2,2000000,4096,2000000));
  assert(!Waveform::valid(alternating,4,1840,3,2000000));
  assert(!Waveform::valid(alternating,4,1840,4096,1000));
}
