#include <Arduino.h>
#include <SPI.h>
#include "../config/hardware.h"

namespace {
constexpr uint8_t partNumber = 0x30;
constexpr uint8_t version = 0x31;
constexpr uint8_t statusRead = 0xC0;
constexpr uint32_t readyTimeoutMs = 100;

bool readStatus(uint8_t address, uint8_t& value) {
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
  SPI.transfer(address | statusRead);
  value = SPI.transfer(0);
  digitalWrite(Hardware::cs, HIGH);
  SPI.endTransaction();
  return true;
}
}

void setup() {
  Serial.begin(115200);
  pinMode(Hardware::cs, OUTPUT);
  digitalWrite(Hardware::cs, HIGH);
  SPI.begin(Hardware::clk, Hardware::miso, Hardware::mosi, Hardware::cs);
}

void loop() {
  uint8_t part = 0, ver = 0;
  if (!readStatus(partNumber, part) || !readStatus(version, ver)) {
    Serial.println("CC1101: SPI ready timeout");
  } else {
    Serial.printf("CC1101: PARTNUM=0x%02X VERSION=0x%02X\n", part, ver);
    Serial.println(part == 0 && ver != 0 && ver != 0xFF
      ? "SPI identification plausible" : "Unexpected identification; check wiring");
  }
  delay(2000);
}
