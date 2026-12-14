
#pragma once
#include <stdint.h>

// Единая тема. Меняй цвета здесь.
namespace Theme {

  constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
  }

  constexpr uint16_t kBg      = rgb(14, 16, 26);
  constexpr uint16_t kSurface = rgb(28, 33, 50);
  constexpr uint16_t kText    = rgb(236, 239, 246);
  constexpr uint16_t kDim     = rgb(120, 129, 155);
  constexpr uint16_t kAccent  = rgb(0, 205, 175);
  constexpr uint16_t kWarn    = rgb(255, 176, 64);

}  // namespace Theme
