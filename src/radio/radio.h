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
enum class Error { None, NotReady, InvalidPayload, DriverError, Busy, Unsupported, NoCapture };
enum class CaptureStatus { Empty, Calibrating, Armed, Receiving, Complete, Timeout, Overflow, Limit, Failed };
namespace CaptureLimits {
constexpr uint32_t maxWaitMs = 30000;
constexpr uint32_t maxDurationMs = 2000;
constexpr size_t maxPulses = 4096;
}
struct CaptureOptions {
  uint32_t waitMs = 10000;
  uint32_t durationMs = 1500;
  uint32_t quietMs = 80;
  int16_t thresholdDbm = -65;
  size_t pulseLimit = CaptureLimits::maxPulses;
  bool autoThreshold = false;
  bool fixedWindow = false;
};
// Experimental raw RF configuration, independent of the packet command profile.
struct RawConfig {
  float frequencyMhz;
  float dataRateKbaud;
  float bandwidthKhz;
  float deviationKhz;
  int8_t powerDbm;
  uint8_t agc2, agc1, agc0;
  CaptureOptions options;
};
struct CaptureInfo {
  CaptureStatus status = CaptureStatus::Empty;
  uint32_t id = 0;
  RadioConfig radio{};
  CaptureOptions options{};
  int16_t peakRssiDbm = -128;
  int16_t liveRssiDbm = -128;
  int16_t backgroundDbm = -128;
  size_t count = 0;
  uint32_t durationUs = 0;
};
struct Result {
  Error error;
  CC1101::Status driverStatus;
  bool ok() const { return error == Error::None; }
};
bool begin(const RadioConfig& config);
bool ready();
bool busy();
void tick();
RawConfig rawConfig();
RawConfig rawDefaults();
RawConfig diagnosticConfig();
bool rawSupported();
int8_t rawMaxPower();
bool validRawConfig(const RawConfig& config);
Result configureRaw(const RawConfig& config, bool persist);
bool validCaptureOptions(const CaptureOptions& options);
Result startCapture(const CaptureOptions& options);
CaptureInfo captureInfo();
const char* captureStatusName(CaptureStatus status);
// Only valid for a completed capture, until the next startCapture.
int32_t capturePulse(size_t index);
Result replay(uint32_t captureId);
// Replay a validated, independently stored waveform without modifying the current capture or configuration.
Result replayWaveform(const RawConfig& config, const int32_t* pulses, size_t count, uint32_t durationUs);
bool validWaveform(const int32_t* pulses, size_t count, uint32_t durationUs);
Result transmit(uint8_t* payload, size_t length);
}
