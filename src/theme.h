#pragma once
#include <stdint.h>

namespace Theme {

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

struct Palette {
  uint16_t bg;
  uint16_t surface;
  uint16_t text;
  uint16_t dim;
  uint16_t accent;
  uint16_t warn;
};

// 15 тем: 9 тёмных + 3 светлых + 2 контрастных + 1 бумажная
static const Palette THEMES[] = {
  // 0: Teal Dark (текущая, по умолчанию)
  { rgb(14,16,26),   rgb(28,33,50),   rgb(236,239,246), rgb(120,129,155), rgb(0,205,175),   rgb(255,176,64) },
  // 1: Blue Dark
  { rgb(10,14,24),   rgb(22,30,48),   rgb(230,236,248), rgb(110,125,155), rgb(70,150,230),  rgb(240,170,60) },
  // 2: Purple Dark
  { rgb(18,12,28),   rgb(34,24,50),   rgb(235,228,246), rgb(130,115,160), rgb(170,120,230), rgb(250,180,80) },
  // 3: Green Dark
  { rgb(10,18,14),   rgb(22,34,26),   rgb(228,240,232), rgb(110,135,120), rgb(80,200,120),  rgb(240,190,70) },
  // 4: Red Dark
  { rgb(22,12,16),   rgb(42,24,30),   rgb(245,230,234), rgb(155,120,130), rgb(220,100,110), rgb(250,180,80) },
  // 5: Amber Dark
  { rgb(20,16,10),   rgb(38,30,18),   rgb(245,240,225), rgb(160,140,110), rgb(230,170,60),  rgb(200,130,180) },
  // 6: Slate Dark
  { rgb(16,18,22),   rgb(30,34,42),   rgb(230,234,240), rgb(125,132,148), rgb(140,160,200), rgb(230,170,80) },
  // 7: Navy
  { rgb(8,14,26),    rgb(18,26,44),   rgb(232,238,250), rgb(110,125,158), rgb(60,140,210),  rgb(245,175,65) },
  // 8: Sepia
  { rgb(28,22,16),   rgb(46,38,28),   rgb(238,232,220), rgb(155,140,120), rgb(200,160,110), rgb(220,120,80) },
  // 9: Light Gray
  { rgb(240,242,245), rgb(220,224,232), rgb(30,34,42), rgb(110,118,130), rgb(30,110,180),  rgb(200,110,30) },
  // 10: Light Cream
  { rgb(248,244,236), rgb(228,224,214), rgb(35,30,22),  rgb(125,115,100), rgb(170,90,40),   rgb(200,90,80) },
  // 11: Light Green
  { rgb(240,245,240), rgb(220,228,220), rgb(25,40,30),  rgb(105,125,112), rgb(40,130,70),   rgb(200,130,40) },
  // 12: High Contrast Dark
  { rgb(0,0,0),       rgb(20,20,20),   rgb(255,255,255), rgb(160,160,160), rgb(0,255,200),  rgb(255,200,0) },
  // 13: High Contrast Light
  { rgb(255,255,255), rgb(235,235,235), rgb(0,0,0),     rgb(100,100,100), rgb(0,80,180),   rgb(200,60,0) },
  // 14: Paper
  { rgb(230,225,215), rgb(210,205,195), rgb(40,35,30),  rgb(120,110,95),  rgb(140,80,40),  rgb(180,60,50) },
};

constexpr int THEME_COUNT = sizeof(THEMES) / sizeof(THEMES[0]);

inline const Palette& get(int idx) {
  if (idx < 0 || idx >= THEME_COUNT) idx = 0;
  return THEMES[idx];
}

}  // namespace Theme