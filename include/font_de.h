#pragma once

#include <lvgl.h>

// Montserrat mit deutschen Umlauten (ÄÖÜäöüß), alle anderen Zeichen und Symbole
// ueber den Fallback aus lv_font_montserrat_N. Erzeugt von tools/make_umlaut_fonts.py.
extern const lv_font_t font_de_14;
extern const lv_font_t font_de_20;
extern const lv_font_t font_de_28;
