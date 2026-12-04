#pragma once

#include <lvgl.h>
#include <stdint.h>

// Betriebsmodi: bestimmen, was der Drehknopf tut
enum class Mode : uint8_t { Volume, Scroll, Zoom };
constexpr int MODE_COUNT = 3;

struct ModeInfo {
  const char *name;    // Anzeigename (Umlaute erlaubt, Schrift font_de)
  const char *symbol;  // LVGL-Symbol
  uint32_t color;      // Akzentfarbe fuer Display und LEDs
};

inline const ModeInfo &modeInfo(Mode m) {
  static const ModeInfo INFOS[MODE_COUNT] = {
      {"Lautstärke", LV_SYMBOL_VOLUME_MAX, 0x2EBD59},
      {"Scrollen", LV_SYMBOL_UP LV_SYMBOL_DOWN, 0x8E4EC6},
      {"Zoom", LV_SYMBOL_EYE_OPEN, 0xF76B15},
  };
  return INFOS[static_cast<int>(m)];
}

inline Mode nextMode(Mode m, int direction) {
  const int i = (static_cast<int>(m) + direction + MODE_COUNT) % MODE_COUNT;
  return static_cast<Mode>(i);
}
