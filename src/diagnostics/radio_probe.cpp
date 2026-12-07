#include <Arduino.h>
#include <SPI.h>
#include "../config/hardware.h"

namespace {
constexpr uint8_t partNumber = 0x30;
constexpr uint8_t version = 0x31;
constexpr uint8_t statusRead = 0xC0;
constexpr uint32_t readyTimeoutMs = 100;

bool exchange(uint8_t header, uint8_t& value, bool read, bool data = true) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(Hardware::cs, LOW);
  const uint32_t start = millis();
  while (digitalRead(Hardware::miso) == HIGH) {
    if (millis() - start >= readyTimeoutMs) {
      digitalWrite(Hardware::cs, HIGH);
      SPI.endTransaction();
      return false;
    }
  }
  SPI.transfer(header);
  if (data) {
    const uint8_t response = SPI.transfer(read ? 0 : value);
    if (read) value = response;
  }
  digitalWrite(Hardware::cs, HIGH);
  SPI.endTransaction();
  return true;
}
bool readStatus(uint8_t address, uint8_t& value) {
  return exchange(address | statusRead, value, true);
}
bool writeRegister(uint8_t address, uint8_t value) {
  return exchange(address, value, false);
}
bool strobe(uint8_t command) {
  uint8_t unused = 0;
  return exchange(command, unused, false, false);
}

// Initial experimental receiver settings, not an established EF111EN profile.
// CC1101 reference oscillator: 26 MHz. Async serial output on GDO0.
constexpr uint32_t radioCrystalHz = 26000000;
constexpr uint32_t receiveHz = 433920000;
constexpr uint32_t frequencyWord = (uint64_t(receiveHz) * 65536 + radioCrystalHz / 2) / radioCrystalHz;
constexpr uint16_t capacity = 4096;
volatile int32_t pulses[capacity];
volatile uint16_t count = 0;
volatile bool armed = false;
volatile bool overflow = false;
volatile uint32_t lastEdge = 0;
volatile bool previousHigh = false;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
constexpr uint32_t captureMs = 2000;
uint32_t started = 0;
uint32_t waiting = 0;
constexpr uint32_t waitMs = 10000;
int baseline = -100;
int peak = -128;
int trigger = -80;
int rssiDbm(uint8_t raw) { return int(int8_t(raw)) / 2 - 74; }

bool ready = false;

void IRAM_ATTR edge() {
  const uint32_t now = micros();
  const bool high = digitalRead(Hardware::gdo0);
  portENTER_CRITICAL_ISR(&mux);
  if (armed) {
    if (count < capacity) {
      const int32_t duration = now - lastEdge;
      pulses[count++] = previousHigh ? duration : -duration;
    } else {
      overflow = true;
      armed = false;
    }
    lastEdge = now;
    previousHigh = high;
  }
  portEXIT_CRITICAL_ISR(&mux);
}

bool configureReceiver() {
  if (!strobe(0x36)) return false; // SIDLE
  const uint8_t settings[][2] = {
    {0x02, 0x0D}, // IOCFG0: asynchronous serial data
    {0x08, 0x30}, // PKTCTRL0: asynchronous serial mode
    {0x0D, uint8_t(frequencyWord >> 16)},
    {0x0E, uint8_t(frequencyWord >> 8)},
    {0x0F, uint8_t(frequencyWord)},
    {0x10, 0xC7}, // MDMCFG4: initial 101.6 kHz bandwidth, rate exponent 7
    {0x11, 0x83}, // MDMCFG3: approximately 3 kbaud
    {0x12, 0x30}, // MDMCFG2: ASK/OOK, no sync
    {0x18, 0x18}, // MCSM0: calibrate on idle to RX
    {0x1B, 0x03}, {0x1C, 0x40}, {0x1D, 0x91} // initial OOK AGC
  };
  for (const auto& setting : settings)
    if (!writeRegister(setting[0], setting[1])) return false;
  return strobe(0x34); // SRX only; no transmit strobe
}
}

void setup() {
  Serial.begin(115200);
  pinMode(Hardware::cs, OUTPUT);
  digitalWrite(Hardware::cs, HIGH);
  SPI.begin(Hardware::clk, Hardware::miso, Hardware::mosi, Hardware::cs);
  pinMode(Hardware::gdo0, INPUT);
  uint8_t part = 0, ver = 0;
  ready = readStatus(partNumber, part) && readStatus(version, ver)
    && part == 0 && ver != 0 && ver != 0xFF && configureReceiver();
  if (!ready) { Serial.println("Receiver initialization failed"); return; }
  attachInterrupt(digitalPinToInterrupt(Hardware::gdo0), edge, CHANGE);
  Serial.println("RX ready. Type c, wait for ARMED, then press remote. Type b for background RSSI.");
}

void loop() {
  if (!ready) { delay(100); return; }
  uint8_t raw = 0;
  if (!readStatus(0x34, raw)) { delay(1); return; }
  const int signal = rssiDbm(raw);
  if (Serial.available() && !started && !waiting) {
    const int command = Serial.read();
    if (command == 'c' || command == 'b') {
      baseline = -128;
      const uint32_t begin = millis();
      while (millis() - begin < 500) {
        if (readStatus(0x34, raw)) baseline = max(baseline, rssiDbm(raw));
        delay(2);
      }
      trigger = baseline + 10;
      Serial.printf("Background peak=%d dBm; trigger=%d dBm\r\n", baseline, trigger);
      if (command == 'c') {
        peak = -128;
        waiting = millis();
        Serial.println("ARMED");
      }
    }
  }
  if (waiting) {
    peak = max(peak, signal);
    if (signal >= trigger) {
      portENTER_CRITICAL(&mux);
      count = 0; overflow = false;
      lastEdge = micros(); previousHigh = digitalRead(Hardware::gdo0);
      armed = true;
      portEXIT_CRITICAL(&mux);
      started = millis();
      waiting = 0;
      Serial.printf("CAPTURE START RSSI=%d dBm\r\n", signal);
    } else if (millis() - waiting >= waitMs) {
      Serial.printf("NO TRIGGER peak=%d dBm\r\n", peak);
      waiting = 0;
    }
  }
  if (started) {
    peak = max(peak, signal);
    if (millis() - started >= captureMs || overflow) {
      portENTER_CRITICAL(&mux);
      armed = false;
      portEXIT_CRITICAL(&mux);
      Serial.printf("CAPTURE count=%u overflow=%u peak=%d dBm signed_us\r\n", count, overflow, peak);
      for (uint16_t i = 0; i < count; ++i) {
        Serial.printf("%ld%s", long(pulses[i]), (i + 1) % 12 == 0 ? "\r\n" : ",");
      }
      Serial.println("\r\nCAPTURE END");
      started = 0;
    }
  }
  delay(1);
}
