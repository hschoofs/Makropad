#include "leds.h"

#include <Adafruit_NeoPixel.h>
#include <Arduino.h>

#include "config.h"
#include "pins.h"
#include "settings.h"

namespace {

Adafruit_NeoPixel strip(LED_RING_COUNT, PIN_LED_RING, NEO_GRB + NEO_KHZ800);

// Aufleuchten einer LED, das ueber 'duration' zur Grundfarbe zurueck ausblendet
struct Flash {
  uint32_t color = 0;
  uint32_t start = 0;
  uint16_t duration = 0;  // 0 = kein Aufleuchten aktiv
};

constexpr uint32_t PREVIEW_MS = 3000;    // Vorschau des Schoner-Effekts beim Einstellen
constexpr uint32_t BREATHE_MS = 4000;    // ein Atemzug
constexpr uint32_t CIRCLE_MS = 2500;     // eine Runde
constexpr uint8_t EFFECT_MIN = 3;        // dunkelste Stufe der Effekte (Anteil 0..255)
constexpr uint8_t EFFECT_MAX = 48;       // hellste Stufe der Effekte

Flash flashes[LED_RING_COUNT];
leds::State state = leds::State::Active;
Mode mode = Mode::Volume;
int position = 0;  // LED, die beim Drehen zuletzt aufgeleuchtet hat
uint32_t previewUntil = 0;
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

uint32_t accent() {
  return settings::ledColor(mode);
}

leds::State effectiveState(uint32_t now) {
  if (previewUntil != 0 && (int32_t)(previewUntil - now) > 0) return leds::State::Idle;
  return state;
}

// Laeuft eine Animation, die regelmaessig neu gezeichnet werden muss?
bool baseAnimated(uint32_t now) {
  if (effectiveState(now) != leds::State::Idle) return false;
  const settings::LedIdle idle = settings::get().ledIdle;
  return idle == settings::LedIdle::Breathe || idle == settings::LedIdle::Circle;
}

// Farbe einer LED ohne Aufleuchten
uint32_t baseColor(int index, uint32_t now) {
  switch (effectiveState(now)) {
    case leds::State::Off:
      return 0;
    case leds::State::Active: {
      const uint8_t share = settings::ledAmbientShare();
      return share ? scale(accent(), share) : 0;
    }
    case leds::State::Idle:
      break;
  }
  switch (settings::get().ledIdle) {
    case settings::LedIdle::Off:
      return 0;
    case settings::LedIdle::Dim: {
      // gedimmt heisst: nie heller als das Grundlicht beim Bedienen
      const uint8_t ambient = settings::ledAmbientShare();
      return scale(accent(), ambient ? min(ambient, config::LED_BRIGHTNESS_IDLE) : config::LED_BRIGHTNESS_IDLE);
    }
    case settings::LedIdle::Breathe: {
      const float phase = (now % BREATHE_MS) / (float)BREATHE_MS;
      const float level = (1.0f - cosf(2.0f * PI * phase)) / 2.0f;
      return scale(accent(), EFFECT_MIN + (uint8_t)(level * (EFFECT_MAX - EFFECT_MIN)));
    }
    case settings::LedIdle::Circle: {
      // Ein Lichtpunkt wandert im Kreis; Nachbar-LEDs leuchten anteilig mit
      float pos = (now % CIRCLE_MS) / (float)CIRCLE_MS * LED_RING_COUNT;
      if (config::LED_RING_REVERSE) pos = LED_RING_COUNT - pos;
      float distance = fabsf(index - pos);
      distance = fminf(distance, LED_RING_COUNT - distance);
      const float level = fmaxf(0.0f, 1.0f - distance / 1.5f);
      return scale(accent(), EFFECT_MIN + (uint8_t)(level * (EFFECT_MAX - EFFECT_MIN)));
    }
  }
  return 0;
}

void flash(int index, uint32_t rgb, uint8_t brightness) {
  flashes[index].color = scale(rgb, brightness);
  flashes[index].start = millis();
  flashes[index].duration = settings::ledFlashMs();
  dirty = true;
}

void flashAll(uint32_t rgb, uint8_t brightness) {
  for (int i = 0; i < LED_RING_COUNT; ++i) {
    flash(i, rgb, brightness);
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
  bool animating = baseAnimated(now);
  for (const Flash &f : flashes) {
    animating |= f.duration != 0;
  }
  if (previewUntil != 0 && (int32_t)(previewUntil - now) <= 0) {
    previewUntil = 0;  // Vorschau vorbei: einmal neu zeichnen
    dirty = true;
  }
  if (!dirty && !animating) {
    return;
  }
  if (now - lastShow < 15) {  // max. ca. 60 Aktualisierungen pro Sekunde
    return;
  }
  lastShow = now;
  dirty = false;

  for (int i = 0; i < LED_RING_COUNT; ++i) {
    Flash &f = flashes[i];
    const uint32_t base = baseColor(i, now);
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

void setState(State value) {
  if (value != state) {
    state = value;
    dirty = true;
  }
}

void previewIdle() {
  previewUntil = millis() + PREVIEW_MS;
  if (previewUntil == 0) previewUntil = 1;
  dirty = true;
}

void onMode(Mode m) {
  mode = m;
  flashAll(accent(), config::LED_BRIGHTNESS_ROTATE);
}

void onRotate(int steps) {
  const int dir = config::LED_RING_REVERSE ? -1 : 1;
  position = ((position + (steps > 0 ? dir : -dir)) % LED_RING_COUNT + LED_RING_COUNT) % LED_RING_COUNT;
  // Bei hellem Grundlicht muss die wandernde LED heller sein, sonst geht sie unter
  const int ambient = settings::ledAmbientShare();
  const uint8_t share = max<int>(config::LED_BRIGHTNESS_ROTATE, min(255, ambient * 2));
  flash(position, accent(), share);
}

void onMute() {
  flashAll(settings::get().muteColor, config::LED_BRIGHTNESS_ACTIVE);
}

void onAction() {
  flashAll(accent(), config::LED_BRIGHTNESS_ACTIVE);
}

void onColor(uint32_t color) {
  flashAll(color, config::LED_BRIGHTNESS_ACTIVE);
}

}  // namespace leds
