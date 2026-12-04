#pragma once

#include <stdint.h>

// Display-Hardware (GC9A01 ueber LovyanGFX) + LVGL-Anbindung
namespace display {

void begin();
void setBrightness(uint8_t percent);

}  // namespace display
