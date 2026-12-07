#include "radio.h"
#include "../diagnostics/diagnostics.h"
#include "../config/hardware.h"
#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/rmt.h>
#include <memory>
#include <new>

using namespace CC1101;
namespace {
Radio radio(Hardware::cs, Hardware::clk, Hardware::miso, Hardware::mosi, Hardware::gdo0);
bool available = false;
RadioConfig activeConfig{};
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
constexpr rmt_channel_t replayChannel = RMT_CHANNEL_0;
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
bool enterRaw() {
  if (!transition(CC1101_CMD_IDLE, 0x01)) return false;
  savedGdo0 = radio.readReg(CC1101_REG_IOCFG0);
  savedGdo2 = radio.readReg(CC1101_REG_IOCFG2);
  savedSync = radio.readRegField(CC1101_REG_MDMCFG2, 2, 0);
  radio.setPacketFormat(PKT_FORMAT_ASYNC_SERIAL);
  radio.setSyncMode(SYNC_MODE_NO_PREAMBLE);
  return true;
}
bool restorePacketMode() {
  // Release the MCU pin before allowing the radio to drive GDO0 again.
  pinMode(Hardware::gdo0, INPUT);
  const bool idle = transition(CC1101_CMD_IDLE, 0x01);
  radio.setPacketFormat(PKT_FORMAT_NORMAL);
  radio.setSyncMode(static_cast<SyncMode>(savedSync));
  radio.writeReg(CC1101_REG_IOCFG0, savedGdo0);
  radio.writeReg(CC1101_REG_IOCFG2, savedGdo2);
  radioBusy = false;
  if (!idle) available = false;
  return idle;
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
  available = true;
  return true;
}

bool Rf::ready() { return available; }
bool Rf::busy() { return radioBusy; }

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
  if (!enterRaw()) {
    radioBusy = false;
    available = false;
    return result(Error::DriverError, STATUS_TIMEOUT);
  }
  const uint32_t id = capture.id + 1;
  capture = CaptureInfo{};
  capture.id = id ? id : 1;
  capture.radio = activeConfig;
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
  capture.status = CaptureStatus::Armed;
  attachInterrupt(digitalPinToInterrupt(Hardware::gdo0), onEdge, CHANGE);
  return result(Error::None);
}

void Rf::tick() {
  if (capture.status != CaptureStatus::Armed && capture.status != CaptureStatus::Receiving) return;
  const uint32_t now = micros();
  if (capture.status == CaptureStatus::Armed && now - armedUs >= capture.options.waitMs * 1000UL) {
    finishCapture(CaptureStatus::Timeout, 0);
    return;
  }
  if (capture.status == CaptureStatus::Receiving) {
    if (overflow) { finishCapture(CaptureStatus::Overflow, 0); return; }
    if (now - triggeredUs >= capture.options.durationMs * 1000UL) {
      finishCapture(CaptureStatus::Limit, 0);
      return;
    }
  }
  if (now - armedUs < rxSettlingUs || now - lastSampleUs < rssiSampleUs) return;
  lastSampleUs = now;
  const int16_t strength = liveRssi();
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
  } else if (capture.status == CaptureStatus::Receiving &&
      now - lastStrongUs >= capture.options.quietMs * 1000UL) {
    finishCapture(CaptureStatus::Complete, lastStrongUs + historyUs);
  }
}

Rf::CaptureInfo Rf::captureInfo() { return capture; }
const char* Rf::captureStatusName(CaptureStatus status) {
  switch (status) {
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
  // Split longer durations into RMT's 15-bit fields without changing level.
  // The total size is bounded by the captured pulse count and duration.
  const size_t maxFields = capture.count + capture.durationUs / maxRmtDuration + 2;
  std::unique_ptr<rmt_item32_t[]> items(new (std::nothrow) rmt_item32_t[(maxFields + 1) / 2]{});
  if (!items) return result(Error::DriverError);
  size_t fields = 0;
  for (size_t i = 0; i < capture.count; ++i) {
    uint32_t remaining = pulseLength(pulses[i]);
    while (remaining) {
      const uint32_t chunk = remaining > maxRmtDuration ? maxRmtDuration : remaining;
      auto& item = items[fields / 2];
      if (fields % 2) { item.duration1 = chunk; item.level1 = pulses[i] > 0; }
      else { item.duration0 = chunk; item.level0 = pulses[i] > 0; }
      ++fields;
      remaining -= chunk;
    }
  }
  radioBusy = true;
  if (!enterRaw()) {
    radioBusy = false;
    available = false;
    return result(Error::DriverError, STATUS_TIMEOUT);
  }
  // GDO0 is the asynchronous TX input. Do not drive against an RX output.
  radio.writeRegField(CC1101_REG_IOCFG0, GDO_CFG_HIGH_Z, 5, 0);
  rmt_config_t config = RMT_DEFAULT_CONFIG_TX(static_cast<gpio_num_t>(Hardware::gdo0), replayChannel);
  config.clk_div = 80; // 80 MHz APB / 80 = 1 microsecond per tick (ESP32).
  config.mem_block_num = 2;
  config.tx_config.carrier_en = false;
  config.tx_config.loop_en = false;
  config.tx_config.idle_output_en = true;
  config.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;
  bool installed = false;
  bool ok = rmt_config(&config) == ESP_OK;
  if (ok) {
    installed = rmt_driver_install(replayChannel, 0, 0) == ESP_OK;
    ok = installed;
  }
  if (ok) {
    uint32_t counterHz = 0;
    ok = rmt_get_counter_clock(replayChannel, &counterHz) == ESP_OK && counterHz == 1000000;
  }
  if (ok) ok = transition(CC1101_CMD_TX, 0x13);
  if (ok) {
    ok = rmt_write_items(replayChannel, items.get(), (fields + 1) / 2, false) == ESP_OK;
    if (ok) ok = rmt_wait_tx_done(replayChannel,
      pdMS_TO_TICKS((capture.durationUs + 999) / 1000 + transitionTimeoutMs)) == ESP_OK;
  }
  // On any error, stop RF before releasing the RMT pin.
  const bool idle = transition(CC1101_CMD_IDLE, 0x01);
  if (installed) {
    rmt_tx_stop(replayChannel);
    if (rmt_driver_uninstall(replayChannel) != ESP_OK) ok = false;
  }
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
