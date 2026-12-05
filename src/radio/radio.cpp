#include "radio.h"
#include "../diagnostics/diagnostics.h"
#include "../config/hardware.h"
#include <Arduino.h>

using namespace CC1101;
namespace {
Radio radio(Hardware::cs, Hardware::clk, Hardware::miso, Hardware::mosi, Hardware::gdo0);
bool available = false;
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
  available = true;
  return true;
}

bool Rf::ready() { return available; }

Rf::Result Rf::transmit(uint8_t* payload, size_t length) {
  if (!available) return {Error::NotReady, static_cast<Status>(0)};
  if (!payload || length == 0 || length > 255 ||
      (length == 1 && payload[0] == 0x55))
    return {Error::InvalidPayload, static_cast<Status>(0)};
  radio.setPacketLengthMode(PKT_LEN_MODE_FIXED, length);
  const Status status = radio.transmit(payload, length);
  return {check(status, "transmit") ? Error::None : Error::DriverError, status};
}
