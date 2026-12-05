#pragma once
#include <stdint.h>

// Default ESP32 VSPI wiring. Override at build time for other boards.
#ifndef FIREPLACE_PIN_CS
#define FIREPLACE_PIN_CS 5
#endif
#ifndef FIREPLACE_PIN_CLK
#define FIREPLACE_PIN_CLK 18
#endif
#ifndef FIREPLACE_PIN_MISO
#define FIREPLACE_PIN_MISO 19
#endif
#ifndef FIREPLACE_PIN_MOSI
#define FIREPLACE_PIN_MOSI 23
#endif
#ifndef FIREPLACE_PIN_GDO0
#define FIREPLACE_PIN_GDO0 21
#endif

namespace Hardware {
constexpr uint8_t cs = FIREPLACE_PIN_CS;
constexpr uint8_t clk = FIREPLACE_PIN_CLK;
constexpr uint8_t miso = FIREPLACE_PIN_MISO;
constexpr uint8_t mosi = FIREPLACE_PIN_MOSI;
constexpr uint8_t gdo0 = FIREPLACE_PIN_GDO0;
}
