#pragma once

// Erzeugt von tools/make_icons.py aus assets/icons/*.png - nicht von Hand aendern.
#include <lvgl.h>

namespace icons {

constexpr int SIZE = 20;
constexpr int COUNT = 64;

// Symbol nach Name (Dateiname ohne .png), nullptr wenn unbekannt
const lv_img_dsc_t *find(const char *name);
// Name des i-ten Symbols (alphabetisch)
const char *name(int index);

}  // namespace icons
