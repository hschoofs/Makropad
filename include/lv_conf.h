// LVGL 8.3 Konfiguration (nur Abweichungen vom Standard; Rest aus lv_conf_internal.h)
#if 1
#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

// Farben: RGB565; Byte-Tausch fuer das Display erledigt LovyanGFX
#define LV_COLOR_DEPTH 16
#define LV_COLOR_16_SWAP 0

// Speicher ueber malloc/free (grosse Bloecke landen automatisch im PSRAM)
#define LV_MEM_CUSTOM 1
#define LV_MEM_CUSTOM_INCLUDE <stdlib.h>
#define LV_MEM_CUSTOM_ALLOC malloc
#define LV_MEM_CUSTOM_FREE free
#define LV_MEM_CUSTOM_REALLOC realloc

// Zeitbasis aus Arduino millis()
#define LV_TICK_CUSTOM 1
#define LV_TICK_CUSTOM_INCLUDE "Arduino.h"
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (millis())

// Bildwiederholung ca. 50 fps
#define LV_DISP_DEF_REFR_PERIOD 20
#define LV_INDEV_DEF_READ_PERIOD 20

#define LV_USE_LOG 0

// GIF-Decoder (Bildschirmschoner)
#define LV_USE_GIF 1

// Schriften (enthalten auch die LV_SYMBOL_*-Symbole)
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_48 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

#endif  // LV_CONF_H
#endif
