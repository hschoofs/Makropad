#pragma once

#include <stddef.h>
#include <stdint.h>

// Zentrale Einstellungen
namespace config {

// --- Drehgeber ---
// Drehrichtung umkehren, falls rechts/links vertauscht sind
constexpr bool ENCODER_REVERSE = false;
// Zustandswechsel pro Rastung (bei den meisten mechanischen Drehgebern 4)
constexpr int ENCODER_STEPS_PER_DETENT = 4;

// --- Lautstaerke-Beschleunigung ---
// Folgt eine Rastung schneller als ..._FAST_MS auf die vorige, werden mehr Schritte gesendet
constexpr uint32_t VOLUME_ACCEL_FAST_MS = 40;    // sehr schnell gedreht
constexpr int VOLUME_ACCEL_FAST_STEPS = 3;
constexpr uint32_t VOLUME_ACCEL_MEDIUM_MS = 80;  // zuegig gedreht
constexpr int VOLUME_ACCEL_MEDIUM_STEPS = 2;

// --- Taster ---
constexpr uint32_t BUTTON_DEBOUNCE_MS = 20;
// Maximale Pause zwischen zwei Klicks fuer einen Doppelklick
constexpr uint32_t DOUBLE_CLICK_GAP_MS = 300;
// Ab dieser Druckdauer gilt es als langer Druck
constexpr uint32_t LONG_PRESS_MS = 600;

// --- Scrollen / Zoom ---
// Standard: rechts drehen = runter scrollen bzw. hineinzoomen
constexpr bool SCROLL_REVERSE = false;
constexpr bool ZOOM_REVERSE = false;

// --- Touch ---
constexpr int TOUCH_SWIPE_MIN_PX = 50;      // Mindeststrecke fuer eine Wischgeste
constexpr uint32_t TOUCH_TAP_MAX_MS = 400;  // laengeres Beruehren ohne Bewegung zaehlt nicht als Tippen

// --- Display ---
constexpr uint8_t DISPLAY_BRIGHTNESS = 60;      // Prozent
constexpr uint32_t SCREENSAVER_DELAY_MS = 5000;  // ohne Eingabe -> Bildschirmschoner

// --- GIFs im Bildschirmschoner ---
// Dateien aus data/gifs/ per "Upload Filesystem Image" aufs Board laden.
// Ohne GIFs zeigt der Bildschirmschoner die rotierenden Ringe.
constexpr const char *GIF_DIR = "/gifs";
constexpr size_t GIF_MAX_BYTES = 4 * 1024 * 1024;  // groessere Dateien werden uebersprungen

// --- LED-Ring ---
constexpr uint32_t LED_COLOR = 0x2EBD59;       // Startfarbe = Farbe des Modus Volume (mode.h)
constexpr uint32_t LED_COLOR_MUTE = 0xE5484D;  // Stumm
constexpr uint8_t LED_BRIGHTNESS_ACTIVE = 80;  // Aufblitzen bei Stumm/Play/Weiter (0..255)
constexpr uint8_t LED_BRIGHTNESS_ROTATE = 20;  // wandernde LED beim Drehen (0..255)
constexpr uint8_t LED_BRIGHTNESS_IDLE = 6;     // Bildschirmschoner, statisch (0..255)
// LED-Reihenfolge auf der Platine laeuft entgegen der Drehrichtung
constexpr bool LED_RING_REVERSE = true;

}  // namespace config
