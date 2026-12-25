#pragma once

#include <stddef.h>
#include <stdint.h>

// Zentrale Einstellungen
namespace config {

// --- Firmware / PC-App ---
// Als Makro, damit die Kennung im Image (src/ota.cpp) daraus zusammengesetzt werden kann
#define MAKROPAD_FIRMWARE_VERSION "0.10.0"
constexpr const char *FIRMWARE_VERSION = MAKROPAD_FIRMWARE_VERSION;
constexpr int PROTOCOL_VERSION = 1;
// App gilt als getrennt, wenn so lange keine Nachricht kam (die App sendet alle 2 s "ping")
constexpr uint32_t APP_TIMEOUT_MS = 5000;
// Makros und GIF-Status (auf dem FAT-Speicher); fehlt die Datei, gelten die Standard-Makros
constexpr const char *CONFIG_FILE = "/makropad.json";
constexpr int MACRO_MAX = 8;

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
// Stufenlose Einstellungen (1 % pro Rastung): Beschleunigung bei schnellem Drehen
constexpr int SETTINGS_ACCEL_FAST_STEPS = 10;
constexpr int SETTINGS_ACCEL_MEDIUM_STEPS = 4;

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
constexpr uint32_t TOUCH_LONG_MS = 700;     // so lange ohne Bewegung halten = Langdruck (meldet sich beim Halten)

// --- Display ---
constexpr uint8_t DISPLAY_BRIGHTNESS = 60;      // Prozent
constexpr uint32_t SCREENSAVER_DELAY_MS = 5000;  // ohne Eingabe -> Bildschirmschoner

// --- GIFs im Bildschirmschoner ---
// GIFs einfach auf das USB-Laufwerk "Makropad" kopieren (Hauptverzeichnis).
// Ohne GIFs zeigt der Bildschirmschoner die rotierenden Ringe.
constexpr const char *GIF_DIR = "/";
// Laufwerk schliesst sich nach so langer Zeit ohne Schreibzugriff selbst
constexpr uint32_t DRIVE_AUTO_CLOSE_MS = 60000;
// Einstellungsseite schliesst sich nach so langer Zeit ohne Bedienung
constexpr uint32_t SETTINGS_TIMEOUT_MS = 30000;
// Makro-Seite: Farbe der Auswahl / Rueckmeldung und Zeit bis zum Schliessen ohne Bedienung
constexpr uint32_t MACRO_COLOR = 0x3E63DD;
constexpr uint32_t MACRO_TIMEOUT_MS = 30000;
constexpr size_t GIF_MAX_BYTES = 4 * 1024 * 1024;  // groessere Dateien werden uebersprungen

// --- Hintergruende fuer Finn (GIF 80x80) ---
constexpr const char *BACKGROUND_DIR = "/backgrounds";
constexpr size_t BACKGROUND_MAX_BYTES = 1024 * 1024;
// Haustiere: ein Unterordner pro Tier (siehe pets.h)
constexpr const char *PET_DIR = "/pets";
constexpr size_t PET_GIF_MAX_BYTES = 512 * 1024;  // je Animation
constexpr int PET_MAX_FRAMES = 600;               // je Tier (je Bild 4 KB im PSRAM)
// Blickrichtung auf dem Display: Tiere, deren Bilder andersherum gezeichnet sind (pet.json "facing"),
// werden beim Zeichnen gespiegelt. Kopf-Effekte und die Info-Zeile wechseln mit die Seite.
constexpr bool PET_FACE_LEFT = true;

// --- LED-Ring ---
constexpr uint32_t LED_COLOR = 0x2EBD59;       // Startfarbe = Farbe des Modus Lautstaerke (mode.h)
constexpr uint32_t LED_COLOR_MUTE = 0xE5484D;  // Stumm
// Gesamthelligkeit stellt man auf dem Geraet ein (Einstellungen -> LEDs, 0..100 %).
// Die Effekte sind Anteile davon (255 = volle eingestellte Helligkeit).
constexpr uint8_t LED_DEFAULT_LEVEL = 60;       // Prozent, entspricht etwa der frueheren festen Helligkeit
constexpr uint8_t LED_BRIGHTNESS_ACTIVE = 255;  // Aufblitzen bei Stumm/Play/Weiter
constexpr uint8_t LED_BRIGHTNESS_ROTATE = 64;   // wandernde LED beim Drehen (ca. 25 %)
constexpr uint8_t LED_BRIGHTNESS_IDLE = 20;     // Bildschirmschoner, statisch (ca. 8 %)
// LED-Reihenfolge auf der Platine laeuft entgegen der Drehrichtung
constexpr bool LED_RING_REVERSE = true;

}  // namespace config
