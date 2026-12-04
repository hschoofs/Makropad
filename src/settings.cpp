#include "settings.h"

#include <Preferences.h>
#include <lvgl.h>

#include "config.h"
#include "display.h"
#include "gifs.h"
#include "leds.h"
#include "applink.h"
#include "storage.h"

namespace {

enum Item { USB_DRIVE, BRIGHTNESS, LEDS, SCREENSAVER, SLEEP, SCROLL_DIRECTION, ITEM_COUNT };

const uint32_t SAVER_DELAYS_MS[] = {5000, 10000, 30000, 60000, 300000, 0};
const char *const SAVER_TEXTS[] = {"5 s", "10 s", "30 s", "1 min", "5 min", "Aus"};
constexpr int SAVER_COUNT = sizeof(SAVER_DELAYS_MS) / sizeof(SAVER_DELAYS_MS[0]);

// Ruhezustand (Display aus), gezaehlt ab der letzten Bedienung
const uint32_t SLEEP_DELAYS_MS[] = {60000, 300000, 900000, 1800000, 3600000, 0};
const char *const SLEEP_TEXTS[] = {"1 min", "5 min", "15 min", "30 min", "60 min", "Aus"};
constexpr int SLEEP_COUNT = sizeof(SLEEP_DELAYS_MS) / sizeof(SLEEP_DELAYS_MS[0]);
constexpr int SLEEP_DEFAULT_INDEX = 2;  // 15 min

constexpr int BRIGHTNESS_MIN = 5;  // darunter ist das Display praktisch schwarz

settings::Values values = {config::DISPLAY_BRIGHTNESS, config::LED_DEFAULT_LEVEL, 0, SLEEP_DEFAULT_INDEX, config::SCROLL_REVERSE};
bool unsaved = false;
Preferences prefs;

int clampInt(int v, int lo, int hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

// Index der Stufe, die am naechsten an 'seconds' liegt (0 = aus passt nur genau)
int nearestIndex(const uint32_t *delaysMs, int count, uint32_t seconds) {
  int best = 0;
  uint32_t bestDiff = UINT32_MAX;
  for (int i = 0; i < count; ++i) {
    const uint32_t s = delaysMs[i] / 1000;
    if ((s == 0) != (seconds == 0)) continue;
    const uint32_t diff = s > seconds ? s - seconds : seconds - s;
    if (diff < bestDiff) {
      bestDiff = diff;
      best = i;
    }
  }
  return best;
}

void addOptions(JsonArray out, const uint32_t *delaysMs, int count) {
  for (int i = 0; i < count; ++i) {
    out.add(delaysMs[i] / 1000);
  }
}

}  // namespace

namespace settings {

void begin() {
  prefs.begin("makropad", true);
  values.brightness = clampInt(prefs.getUChar("bright", values.brightness), BRIGHTNESS_MIN, 100);
  values.ledLevel = clampInt(prefs.getUChar("led", values.ledLevel), 0, 100);
  values.saverIndex = clampInt(prefs.getUChar("saver", values.saverIndex), 0, SAVER_COUNT - 1);
  values.sleepIndex = clampInt(prefs.getUChar("sleep", values.sleepIndex), 0, SLEEP_COUNT - 1);
  values.scrollReverse = prefs.getBool("scrollrev", values.scrollReverse);
  prefs.end();
}

void applyAll() {
  display::setBrightness(values.brightness);
  leds::refresh();
}

const Values &get() {
  return values;
}

uint32_t screensaverDelayMs() {
  return SAVER_DELAYS_MS[values.saverIndex];
}

uint32_t sleepDelayMs() {
  return SLEEP_DELAYS_MS[values.sleepIndex];
}

int count() {
  return ITEM_COUNT;
}

const char *name(int item) {
  switch (item) {
    case USB_DRIVE: return "USB-Laufwerk";
    case BRIGHTNESS: return "Helligkeit";
    case LEDS: return "LEDs";
    case SCREENSAVER: return "Bildschirmschoner";
    case SLEEP: return "Ruhezustand";
    case SCROLL_DIRECTION: return "Scrollrichtung";
  }
  return "";
}

const char *symbol(int item) {
  switch (item) {
    case USB_DRIVE: return LV_SYMBOL_USB;
    case BRIGHTNESS: return LV_SYMBOL_IMAGE;
    case LEDS: return LV_SYMBOL_CHARGE;
    case SCREENSAVER: return LV_SYMBOL_PLAY;
    case SLEEP: return LV_SYMBOL_POWER;
    case SCROLL_DIRECTION: return LV_SYMBOL_UP LV_SYMBOL_DOWN;
  }
  return "";
}

bool isContinuous(int item) {
  return item == BRIGHTNESS || item == LEDS;
}

bool isToggle(int item) {
  return item == USB_DRIVE || item == SCROLL_DIRECTION;
}

String valueText(int item) {
  switch (item) {
    case USB_DRIVE:
      if (applink::appConnected()) return "Gesperrt";
      return storage::driveEnabled() ? "An" : "Aus";
    case BRIGHTNESS: return String(values.brightness) + " %";
    case LEDS: return values.ledLevel == 0 ? String("Aus") : String(values.ledLevel) + " %";
    case SCREENSAVER: return SAVER_TEXTS[values.saverIndex];
    case SLEEP: return SLEEP_TEXTS[values.sleepIndex];
    case SCROLL_DIRECTION: return values.scrollReverse ? "Umgekehrt" : "Normal";
  }
  return "";
}

bool isOn(int item) {
  switch (item) {
    case USB_DRIVE: return storage::driveEnabled();
    case LEDS: return values.ledLevel > 0;
    case SCREENSAVER: return screensaverDelayMs() != 0;
    case SLEEP: return sleepDelayMs() != 0;
  }
  return true;
}

int valuePercent(int item) {
  switch (item) {
    case BRIGHTNESS: return values.brightness;
    case LEDS: return values.ledLevel;
    case SCREENSAVER: return values.saverIndex * 100 / (SAVER_COUNT - 1);
    case SLEEP: return values.sleepIndex * 100 / (SLEEP_COUNT - 1);
  }
  return -1;
}

String detailText(int item) {
  switch (item) {
    case USB_DRIVE: {
      if (applink::appConnected()) return "App verbunden";
      char text[48];
      snprintf(text, sizeof(text), "%d GIFs, %.1f MB frei", gifs::count(), storage::freeKB() / 1024.0f);
      return text;
    }
    case SLEEP:
      return sleepDelayMs() ? "Display aus ohne Bedienung" : "";
    case SCROLL_DIRECTION:
      return values.scrollReverse ? "Rechts drehen = hoch" : "Rechts drehen = runter";
  }
  return "";
}

void toggle(int item) {
  switch (item) {
    case USB_DRIVE:
      if (!applink::appConnected()) {  // App und Laufwerk duerfen nicht gleichzeitig schreiben
        storage::setDriveEnabled(!storage::driveEnabled());
      }
      break;
    case SCROLL_DIRECTION:
      values.scrollReverse = !values.scrollReverse;
      unsaved = true;
      save();
      break;
  }
}

void adjust(int item, int delta) {
  switch (item) {
    case BRIGHTNESS:
      values.brightness = clampInt(values.brightness + delta, BRIGHTNESS_MIN, 100);
      display::setBrightness(values.brightness);
      break;
    case LEDS:
      values.ledLevel = clampInt(values.ledLevel + delta, 0, 100);
      leds::onAction();  // Vorschau
      break;
    case SCREENSAVER:
      values.saverIndex = clampInt(values.saverIndex + (delta > 0 ? 1 : -1), 0, SAVER_COUNT - 1);
      break;
    case SLEEP:
      values.sleepIndex = clampInt(values.sleepIndex + (delta > 0 ? 1 : -1), 0, SLEEP_COUNT - 1);
      break;
    default:
      return;
  }
  unsaved = true;
}

void save() {
  if (!unsaved) return;
  prefs.begin("makropad", false);
  prefs.putUChar("bright", values.brightness);
  prefs.putUChar("led", values.ledLevel);
  prefs.putUChar("saver", values.saverIndex);
  prefs.putUChar("sleep", values.sleepIndex);
  prefs.putBool("scrollrev", values.scrollReverse);
  prefs.end();
  unsaved = false;
}

void toJson(JsonObject out) {
  out["brightness"] = values.brightness;
  out["brightness_min"] = BRIGHTNESS_MIN;
  out["leds"] = values.ledLevel;
  out["screensaver_s"] = SAVER_DELAYS_MS[values.saverIndex] / 1000;
  addOptions(out["screensaver_options_s"].to<JsonArray>(), SAVER_DELAYS_MS, SAVER_COUNT);
  out["sleep_s"] = SLEEP_DELAYS_MS[values.sleepIndex] / 1000;
  addOptions(out["sleep_options_s"].to<JsonArray>(), SLEEP_DELAYS_MS, SLEEP_COUNT);
  out["scroll_reverse"] = values.scrollReverse;
}

void fromJson(JsonObjectConst in) {
  if (in["brightness"].is<int>()) {
    values.brightness = clampInt(in["brightness"].as<int>(), BRIGHTNESS_MIN, 100);
    display::setBrightness(values.brightness);
  }
  if (in["leds"].is<int>()) {
    values.ledLevel = clampInt(in["leds"].as<int>(), 0, 100);
    leds::refresh();
  }
  if (in["screensaver_s"].is<uint32_t>()) {
    values.saverIndex = nearestIndex(SAVER_DELAYS_MS, SAVER_COUNT, in["screensaver_s"].as<uint32_t>());
  }
  if (in["sleep_s"].is<uint32_t>()) {
    values.sleepIndex = nearestIndex(SLEEP_DELAYS_MS, SLEEP_COUNT, in["sleep_s"].as<uint32_t>());
  }
  if (in["scroll_reverse"].is<bool>()) {
    values.scrollReverse = in["scroll_reverse"].as<bool>();
  }
  unsaved = true;
  save();
}

}  // namespace settings
