#pragma once
#include <cc1101.h>
#include <stddef.h>
#include <stdint.h>

struct RadioConfig {
  CC1101::Modulation modulation;
  float freq_mhz;
  float datarate_kbaud;
  float rx_bw_khz;
  uint8_t fixed_len;
  float deviation_khz;
  int8_t power_dbm;
  uint8_t preamble_bits;
  uint16_t sync_word;
};

namespace Rf {
enum class Error { None, NotReady, InvalidPayload, DriverError };
struct Result {
  Error error;
  CC1101::Status driverStatus;
  bool ok() const { return error == Error::None; }
};
bool begin(const RadioConfig& config);
bool ready();
Result transmit(uint8_t* payload, size_t length);
}
