#include "leds.h"

#include <Adafruit_NeoPixel.h>
#include <Arduino.h>

#include "config.h"
#include "pins.h"
#include "settings.h"

namespace {

Adafruit_NeoPixel strip(LED_RING_COUNT, PIN_LED_RING, NEO_GRB + NEO_KHZ800);

// Aufblitzen einer LED, das ueber 'duration' zur Grundfarbe zurueck ausblendet
struct Flash {
  uint32_t color = 0;
  uint32_t start = 0;
  uint16_t duration = 0;  // 0 = kein Aufblitzen aktiv
};

Flash flashes[LED_RING_COUNT];
bool idle = false;
uint32_t accent = config::LED_COLOR;  // Farbe des aktuellen Modus
int position = 0;  // LED, die beim Drehen zuletzt aufgeleuchtet hat
bool dirty = true;
uint32_t lastShow = 0;

// Tatsaechliche Helligkeit 0..255 fuer einen Effekt-Anteil (0..255 relativ zur Gesamthelligkeit).
// Die LED-Einstellung (0..100 %) wird gamma-korrigiert, damit jeder Schritt gleich stark wirkt.
uint8_t effectiveBrightness(uint8_t share) {
  const float level = settings::get().ledLevel / 100.0f;
  if (level <= 0.0f || share == 0) return 0;
  const float master = 255.0f * powf(level, 2.2f);
  const int value = (int)(master * share / 255.0f + 0.5f);
  return value < 1 ? 1 : value;  // sichtbar bleiben, solange die LEDs nicht "Aus" sind
}

// Farbe (0xRRGGBB) mit einem Effekt-Anteil (0..255) skalieren
uint32_t scale(uint32_t rgb, uint8_t share) {
  const uint8_t brightness = effectiveBrightness(share);
  const uint8_t r = ((rgb >> 16) & 0xFF) * brightness / 255;
  const uint8_t g = ((rgb >> 8) & 0xFF) * brightness / 255;
  const uint8_t b = (rgb & 0xFF) * brightness / 255;
  return (uint32_t(r) << 16) | (uint32_t(g) << 8) | b;
}

// Lineare Mischung zweier Farben, t = 0..255 (0 = a, 255 = b)
uint32_t mix(uint32_t a, uint32_t b, uint8_t t) {
  auto ch = [&](int shift) -> uint32_t {
    const int ca = (a >> shift) & 0xFF;
    const int cb = (b >> shift) & 0xFF;
    return uint32_t(ca + (cb - ca) * t / 255) << shift;
  };
  return ch(16) | ch(8) | ch(0);
}

uint32_t baseColor() {
  return idle ? scale(accent, config::LED_BRIGHTNESS_IDLE) : 0;
}

void flash(int index, uint32_t rgb, uint8_t brightness, uint16_t duration) {
  flashes[index].color = scale(rgb, brightness);
  flashes[index].start = millis();
  flashes[index].duration = duration;
  dirty = true;
}

void flashAll(uint32_t rgb, uint8_t brightness, uint16_t duration) {
  for (int i = 0; i < LED_RING_COUNT; ++i) {
    flash(i, rgb, brightness, duration);
  }
}

}  // namespace

namespace leds {

void begin() {
  strip.begin();
  strip.setBrightness(255);  // Helligkeit wird ueber die Farben selbst gesteuert
  strip.clear();
  strip.show();
}

void update() {
  const uint32_t now = millis();
  bool animating = false;
  for (const Flash &f : flashes) {
    animating |= f.duration != 0;
  }
  if (!dirty && !animating) {
    return;
  }
  if (now - lastShow < 15) {  // max. ca. 60 Aktualisierungen pro Sekunde
    return;
  }
  lastShow = now;
  dirty = false;

  const uint32_t base = baseColor();
  for (int i = 0; i < LED_RING_COUNT; ++i) {
    Flash &f = flashes[i];
    uint32_t color = base;
    if (f.duration != 0) {
      const uint32_t elapsed = now - f.start;
      if (elapsed >= f.duration) {
        f.duration = 0;
      } else {
        const uint8_t remaining = 255 - elapsed * 255 / f.duration;
        color = mix(base, f.color, remaining);
      }
    }
    strip.setPixelColor(i, color);
  }
  strip.show();
}

void refresh() {
  dirty = true;
}

void setIdle(bool value) {
  if (value != idle) {
    idle = value;
    dirty = true;
  }
}

void onRotate(int steps) {
  const int dir = config::LED_RING_REVERSE ? -1 : 1;
  position = ((position + (steps > 0 ? dir : -dir)) % LED_RING_COUNT + LED_RING_COUNT) % LED_RING_COUNT;
  flash(position, accent, config::LED_BRIGHTNESS_ROTATE, 500);
}

void onMute() {
  flashAll(config::LED_COLOR_MUTE, config::LED_BRIGHTNESS_ACTIVE, 700);
}

void onAction() {
  flashAll(accent, config::LED_BRIGHTNESS_ACTIVE, 500);
}

void onColor(uint32_t color) {
  flashAll(color, config::LED_BRIGHTNESS_ACTIVE, 500);
}

}  // namespace leds

namespace leds {

void onMode(uint32_t color) {
  accent = color;
  flashAll(accent, config::LED_BRIGHTNESS_ROTATE, 600);
}

}  // namespace leds
