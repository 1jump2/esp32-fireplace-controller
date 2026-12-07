#include "radio.h"
#include "../diagnostics/diagnostics.h"
#include "../config/hardware.h"
#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/rmt_tx.h>
#include <driver/rmt_encoder.h>
#include <memory>
#include <new>
#include <Preferences.h>
#include <cmath>

using namespace CC1101;
namespace {
Radio radio(Hardware::cs, Hardware::clk, Hardware::miso, Hardware::mosi, Hardware::gdo0);
bool available = false;
RadioConfig activeConfig{};
Rf::RawConfig raw{}, defaults{};
struct StoredRaw { uint32_t version; Rf::RawConfig config; };
constexpr uint32_t rawStorageVersion = 1;
constexpr char rawNamespace[] = "fc_raw_rf";
constexpr char rawKey[] = "config";
constexpr uint32_t calibrationUs = 500000;
constexpr int16_t noiseMarginDb = 10;
using Rf::CaptureStatus;
using Rf::CaptureLimits::maxPulses;
Rf::CaptureInfo capture;
bool radioBusy = false;
constexpr uint32_t transitionTimeoutMs = 100;
// Retain a bounded history before the RSSI trigger, since RSSI is polled
// while the GPIO edges are timestamped independently in an interrupt.
constexpr size_t historyCapacity = 256;
constexpr uint32_t historyUs = 5000;
constexpr uint32_t rssiSampleUs = 1000;
constexpr uint32_t rxSettlingUs = 5000;
constexpr uint32_t maxRmtDuration = 32767;
constexpr uint32_t replayResolutionHz = 1000000;
struct Edge { int32_t pulse; uint32_t endUs; };
Edge history[historyCapacity];
int32_t pulses[maxPulses];
uint32_t ends[maxPulses];
size_t historyNext = 0, historyCount = 0;
volatile size_t pulseCount = 0;
volatile bool recording = false, overflow = false, haveEdge = false;
volatile uint32_t lastEdgeUs = 0;
volatile bool lastLevel = false;
size_t pulseLimit = maxPulses;
uint32_t armedUs = 0, triggeredUs = 0, lastStrongUs = 0, lastSampleUs = 0;
portMUX_TYPE edgeLock = portMUX_INITIALIZER_UNLOCKED;
uint8_t savedGdo0, savedGdo2, savedSync;
void IRAM_ATTR onEdge() {
  const uint32_t now = micros();
  const bool level = gpio_get_level(static_cast<gpio_num_t>(Hardware::gdo0));
  portENTER_CRITICAL_ISR(&edgeLock);
  if (haveEdge && level != lastLevel) {
    const uint32_t delta = now - lastEdgeUs;
    if (delta && delta <= INT32_MAX) {
      const int32_t pulse = lastLevel ? static_cast<int32_t>(delta) : -static_cast<int32_t>(delta);
      if (recording) {
        if (pulseCount < pulseLimit) {
          pulses[pulseCount] = pulse;
          ends[pulseCount++] = now;
        } else overflow = true;
      } else {
        history[historyNext] = {pulse, now};
        historyNext = (historyNext + 1) % historyCapacity;
        if (historyCount < historyCapacity) ++historyCount;
      }
    }
  }
  lastEdgeUs = now;
  lastLevel = level;
  haveEdge = true;
  portEXIT_CRITICAL_ISR(&edgeLock);
}
bool transition(uint8_t command, uint8_t expectedMarcState) {
  radio.sendCmd(command);
  const uint32_t started = millis();
  do {
    if (radio.readRegField(CC1101_REG_MARCSTATE, 4, 0) == expectedMarcState &&
        radio.readRegField(CC1101_REG_MARCSTATE, 4, 0) == expectedMarcState) return true;
    delayMicroseconds(100);
    yield();
  } while (millis() - started < transitionTimeoutMs);
  return false;
}
bool applyRadio(const RadioConfig& cfg) {
  return radio.setFrequency(cfg.freq_mhz) == STATUS_OK &&
    radio.setFrequencyDeviation(cfg.deviation_khz) == STATUS_OK &&
    radio.setDataRate(cfg.datarate_kbaud) == STATUS_OK &&
    radio.setRxBandwidth(cfg.rx_bw_khz) == STATUS_OK;
}
RadioConfig rawRadio(const Rf::RawConfig& settings) {
  auto cfg = activeConfig;
  cfg.freq_mhz = settings.frequencyMhz;
  cfg.datarate_kbaud = settings.dataRateKbaud;
  cfg.rx_bw_khz = settings.bandwidthKhz;
  cfg.deviation_khz = settings.deviationKhz;
  cfg.power_dbm = settings.powerDbm;
  return cfg;
}
bool restorePacketMode();
bool enterRaw(const Rf::RawConfig& settings) {
  if (!transition(CC1101_CMD_IDLE, 0x01)) return false;
  savedGdo0 = radio.readReg(CC1101_REG_IOCFG0);
  savedGdo2 = radio.readReg(CC1101_REG_IOCFG2);
  savedSync = radio.readRegField(CC1101_REG_MDMCFG2, 2, 0);
  if (!applyRadio(rawRadio(settings))) { restorePacketMode(); return false; }
  radio.setOutputPower(settings.powerDbm);
  radio.writeReg(CC1101_REG_AGCCTRL2, settings.agc2);
  radio.writeReg(CC1101_REG_AGCCTRL1, settings.agc1);
  radio.writeReg(CC1101_REG_AGCCTRL0, settings.agc0);
  radio.setPacketFormat(PKT_FORMAT_ASYNC_SERIAL);
  radio.setSyncMode(SYNC_MODE_NO_PREAMBLE);
  return true;
}
bool restorePacketMode() {
  // Release the MCU pin before allowing the radio to drive GDO0 again.
  pinMode(Hardware::gdo0, INPUT);
  const bool idle = transition(CC1101_CMD_IDLE, 0x01);
  const bool restored = idle && applyRadio(activeConfig);
  if (restored) {
    radio.setOutputPower(activeConfig.power_dbm);
    radio.writeReg(CC1101_REG_AGCCTRL2, defaults.agc2);
    radio.writeReg(CC1101_REG_AGCCTRL1, defaults.agc1);
    radio.writeReg(CC1101_REG_AGCCTRL0, defaults.agc0);
  }
  radio.setPacketFormat(PKT_FORMAT_NORMAL);
  radio.setSyncMode(static_cast<SyncMode>(savedSync));
  radio.writeReg(CC1101_REG_IOCFG0, savedGdo0);
  radio.writeReg(CC1101_REG_IOCFG2, savedGdo2);
  radioBusy = false;
  if (!restored) available = false;
  return restored;
}
int16_t liveRssi() {
  // getRSSI() is a cached FIFO-packet measurement, not live RSSI.
  return static_cast<int8_t>(radio.readReg(CC1101_REG_RSSI)) / 2 - 74;
}
uint32_t pulseLength(int32_t pulse) {
  return pulse < 0 ? static_cast<uint32_t>(-static_cast<int64_t>(pulse)) : static_cast<uint32_t>(pulse);
}
void finishCapture(CaptureStatus status, uint32_t cutoffUs) {
  detachInterrupt(digitalPinToInterrupt(Hardware::gdo0));
  portENTER_CRITICAL(&edgeLock);
  const bool lost = overflow;
  size_t count = pulseCount;
  recording = false;
  portEXIT_CRITICAL(&edgeLock);
  if (lost) status = CaptureStatus::Overflow;
  if (status == CaptureStatus::Complete) {
    // Remove post-burst edges outside the RSSI-qualified window. Never
    // invent a final pulse whose terminating edge was not observed.
    while (count && static_cast<int32_t>(ends[count - 1] - cutoffUs) > 0) --count;
    uint32_t duration = 0;
    for (size_t i = 0; i < count; ++i) {
      const uint32_t length = pulseLength(pulses[i]);
      if (length > Rf::CaptureLimits::maxDurationMs * 1000UL - duration) {
        status = CaptureStatus::Limit;
        break;
      }
      duration += length;
    }
    if (count < 2) status = CaptureStatus::Failed;
    if (status == CaptureStatus::Complete) {
      capture.count = count;
      capture.durationUs = duration;
    }
  }
  if (!restorePacketMode()) status = CaptureStatus::Failed;
  if (status != CaptureStatus::Complete) {
    capture.count = 0;
    capture.durationUs = 0;
  }
  capture.status = status;
}
Rf::Result result(Rf::Error error, Status status = STATUS_OK) { return {error, status}; }
bool check(Status status, const char* operation) {
  if (status == static_cast<Status>(0)) return true;
  Diagnostics::recordRadioError(operation, status);
  Serial.print("[RF] ");
  Serial.print(operation);
  Serial.print(": ");
  Serial.println(status);
  return false;
}
}

bool Rf::begin(const RadioConfig& cfg) {
  available = false;
  if (!check(radio.begin(), "begin")) return false;
  radio.setModulation(cfg.modulation);
  if (!check(radio.setFrequency(cfg.freq_mhz), "frequency") ||
      !check(radio.setFrequencyDeviation(cfg.deviation_khz), "deviation") ||
      !check(radio.setDataRate(cfg.datarate_kbaud), "data rate") ||
      !check(radio.setRxBandwidth(cfg.rx_bw_khz), "bandwidth")) return false;
  radio.setOutputPower(cfg.power_dbm);
  radio.setAddressFilteringMode(ADDR_FILTER_MODE_NONE);
  radio.setPreambleLength(cfg.preamble_bits);
  radio.setSyncWord(cfg.sync_word);
  radio.setSyncMode(SYNC_MODE_16_16);
  radio.setCrc(false);
  radio.setDataWhitening(false);
  radio.setManchester(false);
  radio.setFEC(false);
  radio.setPacketFormat(PKT_FORMAT_NORMAL);
  activeConfig = cfg;
  defaults = {cfg.freq_mhz, cfg.datarate_kbaud, cfg.rx_bw_khz, cfg.deviation_khz,
    cfg.power_dbm, radio.readReg(CC1101_REG_AGCCTRL2), radio.readReg(CC1101_REG_AGCCTRL1),
    radio.readReg(CC1101_REG_AGCCTRL0), {}};
  raw = defaults;
  Preferences prefs;
  if (rawSupported() && prefs.begin(rawNamespace, true)) {
    StoredRaw stored{};
    if (prefs.getBytesLength(rawKey) == sizeof(stored) &&
        prefs.getBytes(rawKey, &stored, sizeof(stored)) == sizeof(stored) &&
        stored.version == rawStorageVersion && validRawConfig(stored.config)) raw = stored.config;
    prefs.end();
  }
  available = true;
  return true;
}

bool Rf::ready() { return available; }
bool Rf::busy() { return radioBusy; }

Rf::RawConfig Rf::rawConfig() { return raw; }
Rf::RawConfig Rf::rawDefaults() { return defaults; }
bool Rf::rawSupported() { return activeConfig.modulation == MOD_ASK_OOK; }
int8_t Rf::rawMaxPower() { return activeConfig.power_dbm; }
Rf::RawConfig Rf::diagnosticConfig() {
  auto c = defaults;
  // Receiver values from radio_probe.cpp: MDMCFG4=C7, MDMCFG3=83.
  // The register pair represents approximately 4.798 kbaud, not 3 kbaud.
  c.bandwidthKhz = 101.5625f;
  c.dataRateKbaud = 26000.0f * (256 + 0x83) * 128 / 268435456;
  c.agc2 = 0x03; c.agc1 = 0x40; c.agc0 = 0x91;
  c.options.durationMs = CaptureLimits::maxDurationMs;
  c.options.autoThreshold = true;
  c.options.fixedWindow = true;
  return c;
}
bool Rf::validRawConfig(const RawConfig& c) {
  // Limit experimental raw TX to the existing 433 MHz hardware band
  // and never allow a higher nominal power than the appliance profile.
  return rawSupported() && c.frequencyMhz >= 433.10f && c.frequencyMhz <= 434.70f &&
    c.dataRateKbaud >= 0.6f && c.dataRateKbaud <= 250.0f &&
    c.bandwidthKhz >= 58.04f && c.bandwidthKhz <= 812.5f &&
    c.deviationKhz >= 1.587f && c.deviationKhz <= 380.85f &&
    c.powerDbm >= -30 && c.powerDbm <= rawMaxPower() &&
    validCaptureOptions(c.options);
}
Rf::Result Rf::configureRaw(const RawConfig& c, bool persist) {
  if (radioBusy) return result(Error::Busy);
  if (!available) return result(Error::NotReady);
  if (!rawSupported()) return result(Error::Unsupported);
  if (!validRawConfig(c)) return result(Error::InvalidPayload);
  if (persist) {
    Preferences prefs;
    const StoredRaw stored{rawStorageVersion, c};
    if (!prefs.begin(rawNamespace, false)) return result(Error::DriverError);
    const bool saved = prefs.putBytes(rawKey, &stored, sizeof(stored)) == sizeof(stored);
    prefs.end();
    if (!saved) return result(Error::DriverError);
  }
  raw = c;
  // Never replay a capture using a different configuration.
  const auto id = capture.id;
  capture = CaptureInfo{};
  capture.id = id;
  return result(Error::None);
}

bool Rf::validCaptureOptions(const CaptureOptions& o) {
  return o.waitMs >= 100 && o.waitMs <= CaptureLimits::maxWaitMs &&
    o.durationMs >= 20 && o.durationMs <= CaptureLimits::maxDurationMs &&
    o.quietMs >= 10 && o.quietMs < o.durationMs &&
    o.thresholdDbm >= -110 && o.thresholdDbm <= -20 &&
    o.pulseLimit >= 2 && o.pulseLimit <= CaptureLimits::maxPulses;
}

Rf::Result Rf::startCapture(const CaptureOptions& o) {
  if (radioBusy) return result(Error::Busy);
  if (!available) return result(Error::NotReady);
  if (!validCaptureOptions(o)) return result(Error::InvalidPayload);
  // OOK exposes the envelope on GDO0 and can be replayed with carrier
  // gating. Continuous-carrier FSK burst boundaries require a different
  // capture representation. Do not imply that it has been implemented.
  if (activeConfig.modulation != MOD_ASK_OOK) return result(Error::Unsupported);
  radioBusy = true;
  if (!enterRaw(raw)) {
    radioBusy = false;
    available = false;
    return result(Error::DriverError, STATUS_TIMEOUT);
  }
  const uint32_t id = capture.id + 1;
  capture = CaptureInfo{};
  capture.id = id ? id : 1;
  capture.radio = rawRadio(raw);
  capture.options = o;
  pulseLimit = o.pulseLimit;
  historyNext = historyCount = pulseCount = 0;
  recording = overflow = haveEdge = false;
  pinMode(Hardware::gdo0, INPUT);
  if (!transition(CC1101_CMD_RX, 0x0d)) {
    finishCapture(CaptureStatus::Failed, 0);
    return result(Error::DriverError, STATUS_TIMEOUT);
  }
  armedUs = lastSampleUs = micros();
  capture.status = o.autoThreshold ? CaptureStatus::Calibrating : CaptureStatus::Armed;
  attachInterrupt(digitalPinToInterrupt(Hardware::gdo0), onEdge, CHANGE);
  return result(Error::None);
}

void Rf::tick() {
  if (capture.status != CaptureStatus::Calibrating && capture.status != CaptureStatus::Armed && capture.status != CaptureStatus::Receiving) return;
  const uint32_t now = micros();
  if (capture.status == CaptureStatus::Armed && now - armedUs >= capture.options.waitMs * 1000UL) {
    finishCapture(CaptureStatus::Timeout, 0);
    return;
  }
  if (capture.status == CaptureStatus::Receiving) {
    if (overflow) { finishCapture(CaptureStatus::Overflow, 0); return; }
    if (now - triggeredUs >= capture.options.durationMs * 1000UL) {
      finishCapture(capture.options.fixedWindow ? CaptureStatus::Complete : CaptureStatus::Limit, now);
      return;
    }
  }
  if (now - armedUs < rxSettlingUs || now - lastSampleUs < rssiSampleUs) return;
  lastSampleUs = now;
  const int16_t strength = liveRssi();
  capture.liveRssiDbm = strength;
  if (capture.status == CaptureStatus::Calibrating) {
    if (strength > capture.backgroundDbm) capture.backgroundDbm = strength;
    if (now - armedUs >= calibrationUs) {
      capture.options.thresholdDbm = constrain(capture.backgroundDbm + noiseMarginDb, -110, -20);
      armedUs = now;
      capture.status = CaptureStatus::Armed;
    }
    return;
  }
  if (strength > capture.peakRssiDbm) capture.peakRssiDbm = strength;
  if (strength >= capture.options.thresholdDbm) {
    lastStrongUs = now;
    if (capture.status == CaptureStatus::Armed) {
      triggeredUs = now;
      portENTER_CRITICAL(&edgeLock);
      const size_t first = (historyNext + historyCapacity - historyCount) % historyCapacity;
      for (size_t i = 0; i < historyCount; ++i) {
        const Edge& edge = history[(first + i) % historyCapacity];
        // A pulse crossing the pretrigger window is not a complete sample.
        if (now - edge.endUs > historyUs ||
            now - edge.endUs + pulseLength(edge.pulse) > historyUs) continue;
        if (pulseCount >= pulseLimit) { overflow = true; break; }
        pulses[pulseCount] = edge.pulse;
        ends[pulseCount++] = edge.endUs;
      }
      recording = true;
      portEXIT_CRITICAL(&edgeLock);
      capture.status = CaptureStatus::Receiving;
    }
  } else if (capture.status == CaptureStatus::Receiving && !capture.options.fixedWindow &&
      now - lastStrongUs >= capture.options.quietMs * 1000UL) {
    finishCapture(CaptureStatus::Complete, lastStrongUs + historyUs);
  }
}

Rf::CaptureInfo Rf::captureInfo() { return capture; }
const char* Rf::captureStatusName(CaptureStatus status) {
  switch (status) {
    case CaptureStatus::Calibrating: return "calibrating";
    case CaptureStatus::Armed: return "armed";
    case CaptureStatus::Receiving: return "receiving";
    case CaptureStatus::Complete: return "complete";
    case CaptureStatus::Timeout: return "timeout";
    case CaptureStatus::Overflow: return "overflow";
    case CaptureStatus::Limit: return "duration_limit";
    case CaptureStatus::Failed: return "failed";
    default: return "empty";
  }
}
int32_t Rf::capturePulse(size_t index) {
  return capture.status == CaptureStatus::Complete && index < capture.count ? pulses[index] : 0;
}

Rf::Result Rf::replay(uint32_t captureId) {
  if (radioBusy) return result(Error::Busy);
  if (!available) return result(Error::NotReady);
  if (capture.status != CaptureStatus::Complete || capture.id != captureId)
    return result(Error::NoCapture);
  return replayWaveform(raw, pulses, capture.count, capture.durationUs);
}

bool Rf::validWaveform(const int32_t* waveform, size_t count, uint32_t durationUs) {
  if (!waveform || count < 2 || count > maxPulses || !durationUs ||
      durationUs > CaptureLimits::maxDurationMs * 1000UL) return false;
  uint32_t sum = 0;
  for (size_t i = 0; i < count; ++i) {
    const auto length = pulseLength(waveform[i]);
    if (!length || length > durationUs - sum) return false;
    if (i && (waveform[i] > 0) == (waveform[i-1] > 0)) return false;
    sum += length;
  }
  return sum == durationUs;
}

Rf::Result Rf::replayWaveform(const RawConfig& settings, const int32_t* waveform, size_t count, uint32_t durationUs) {
  if (radioBusy) return result(Error::Busy);
  if (!available) return result(Error::NotReady);
  if (!rawSupported()) return result(Error::Unsupported);
  if (!validRawConfig(settings) || !validWaveform(waveform, count, durationUs)) return result(Error::InvalidPayload);
  // Reuse the same RMT encoder and transport for both live and stored captures.
  const size_t maxFields = count + durationUs / maxRmtDuration + 2;
  std::unique_ptr<rmt_symbol_word_t[]> items(new (std::nothrow) rmt_symbol_word_t[(maxFields + 1) / 2]{});
  if (!items) return result(Error::DriverError);
  size_t fields = 0;
  for (size_t i = 0; i < count; ++i) {
    uint32_t remaining = pulseLength(waveform[i]);
    while (remaining) {
      const uint32_t chunk = remaining > maxRmtDuration ? maxRmtDuration : remaining;
      auto& item = items[fields / 2];
      if (fields % 2) { item.duration1 = chunk; item.level1 = waveform[i] > 0; }
      else { item.duration0 = chunk; item.level0 = waveform[i] > 0; }
      ++fields;
      remaining -= chunk;
    }
  }
  radioBusy = true;
  if (!enterRaw(settings)) {
    radioBusy = false;
    available = false;
    return result(Error::DriverError, STATUS_TIMEOUT);
  }
  // GDO0 is the asynchronous TX input. Do not drive against an RX output.
  radio.writeRegField(CC1101_REG_IOCFG0, GDO_CFG_HIGH_Z, 5, 0);
  rmt_channel_handle_t channel = nullptr;
  rmt_encoder_handle_t encoder = nullptr;
  rmt_tx_channel_config_t config{};
  config.gpio_num = static_cast<gpio_num_t>(Hardware::gdo0);
  config.clk_src = RMT_CLK_SRC_DEFAULT;
  config.resolution_hz = replayResolutionHz;
  config.mem_block_symbols = 2 * SOC_RMT_MEM_WORDS_PER_CHANNEL;
  config.trans_queue_depth = 1;
  rmt_copy_encoder_config_t encoderConfig{};
  rmt_transmit_config_t transmitConfig{}; // Single transmission, idle low.
  bool enabled = false;
  bool ok = rmt_new_tx_channel(&config, &channel) == ESP_OK;
  if (ok) ok = rmt_new_copy_encoder(&encoderConfig, &encoder) == ESP_OK;
  if (ok) {
    enabled = rmt_enable(channel) == ESP_OK;
    ok = enabled;
  }
  if (ok) ok = transition(CC1101_CMD_TX, 0x13);
  if (ok) {
    ok = rmt_transmit(channel, encoder, items.get(),
      ((fields + 1) / 2) * sizeof(rmt_symbol_word_t), &transmitConfig) == ESP_OK;
    if (ok) ok = rmt_tx_wait_all_done(channel,
      (durationUs + 999) / 1000 + transitionTimeoutMs) == ESP_OK;
  }
  // End RF before releasing the waveform generator. Disabling the channel
  // also stops a transaction that timed out.
  const bool idle = transition(CC1101_CMD_IDLE, 0x01);
  bool stopped = !enabled || rmt_disable(channel) == ESP_OK;
  bool released = stopped && (!channel || rmt_del_channel(channel) == ESP_OK);
  if (released && encoder && rmt_del_encoder(encoder) != ESP_OK) ok = false;
  if (!released) {
    // Do not free a buffer still potentially referenced by the peripheral.
    // Fail closed until reboot rather than attempt another transmission.
    (void)items.release();
    available = false;
    ok = false;
  }
  gpio_reset_pin(static_cast<gpio_num_t>(Hardware::gdo0));
  const bool restored = restorePacketMode();
  if (!idle || !restored) available = false;
  return result(ok && idle && restored ? Error::None : Error::DriverError);
}

Rf::Result Rf::transmit(uint8_t* payload, size_t length) {
  if (radioBusy) return result(Error::Busy);
  if (!available) return {Error::NotReady, static_cast<Status>(0)};
  if (!payload || length == 0 || length > 255 ||
      (length == 1 && payload[0] == 0x55))
    return {Error::InvalidPayload, static_cast<Status>(0)};
  radio.setPacketLengthMode(PKT_LEN_MODE_FIXED, length);
  const Status status = radio.transmit(payload, length);
  return {check(status, "transmit") ? Error::None : Error::DriverError, status};
}
