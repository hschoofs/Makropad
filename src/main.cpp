#include <Arduino.h>
#include <LittleFS.h>
#include <esp_ota_ops.h>

#include "config.h"
#include "display.h"
#include "gifs.h"
#include "hid.h"
#include "input.h"
#include "leds.h"
#include "mode.h"
#include "pins.h"
#include "touch.h"
#include "ui.h"

// Drehgeber + Taster steuern je nach Modus Lautstaerke, Scrollen oder Zoom per USB-HID,
// Wischen auf dem Display wechselt den Modus. Das Display zeigt die Aktion an
// und nach 5 s Ruhe den Bildschirmschoner.
// Jede Aktion wird zusaetzlich im seriellen Monitor protokolliert.
// Systeminfos erscheinen, sobald der Monitor verbindet, und auf Eingabe von 'i'.

static Mode mode = Mode::Volume;
static bool touchOk = false;
static bool fsOk = false;

static void printSystemInfo() {
  Serial.println();
  Serial.println("=== Makropad ===");
  Serial.printf("Chip:     %s Rev %d, %d Kerne, %lu MHz\n", ESP.getChipModel(), ESP.getChipRevision(),
                ESP.getChipCores(), (unsigned long)ESP.getCpuFreqMHz());
  Serial.printf("Flash:    %lu MB\n", (unsigned long)(ESP.getFlashChipSize() / (1024 * 1024)));
  Serial.printf("PSRAM:    %lu KB (frei: %lu KB)\n", (unsigned long)(ESP.getPsramSize() / 1024),
                (unsigned long)(ESP.getFreePsram() / 1024));
  Serial.printf("Heap:     %lu KB frei\n", (unsigned long)(ESP.getFreeHeap() / 1024));
  // getFreeSketchSpace() setzt eine OTA-Partition voraus; wir haben nur "factory"
  const esp_partition_t *app = esp_ota_get_running_partition();
  Serial.printf("Sketch:   %lu KB von %lu KB\n", (unsigned long)(ESP.getSketchSize() / 1024),
                (unsigned long)(app->size / 1024));

  if (fsOk) {
    Serial.printf("LittleFS: %lu KB gesamt, %lu KB belegt\n", (unsigned long)(LittleFS.totalBytes() / 1024),
                  (unsigned long)(LittleFS.usedBytes() / 1024));
  } else {
    Serial.println("LittleFS: FEHLER beim Einbinden");
  }
  Serial.printf("GIFs:     %d in %s\n", gifs::count(), config::GIF_DIR);
  Serial.printf("Taster:   %s\n", input::buttonRawPressed() ? "gedrueckt" : "offen");
  Serial.printf("Touch:    %s\n", touchOk ? "OK" : "FEHLER (Controller antwortet nicht)");
  Serial.printf("Modus:    %s\n", modeInfo(mode).name);
  Serial.println();
}

// Schritte pro Rastung abhaengig von der Drehgeschwindigkeit
static int accelSteps(int8_t delta) {
  static uint32_t lastAt = 0;
  static int8_t lastDelta = 0;
  const uint32_t now = millis();
  const uint32_t gap = now - lastAt;
  const bool sameDirection = delta == lastDelta;
  lastAt = now;
  lastDelta = delta;

  if (sameDirection && gap < config::VOLUME_ACCEL_FAST_MS) return config::VOLUME_ACCEL_FAST_STEPS;
  if (sameDirection && gap < config::VOLUME_ACCEL_MEDIUM_MS) return config::VOLUME_ACCEL_MEDIUM_STEPS;
  return 1;
}


static void setMode(Mode m) {
  mode = m;
  ui::setMode(m);
  leds::onMode(modeInfo(m).color);
  Serial.printf("[%7lu] Modus: %s\n", millis(), modeInfo(m).name);
}

static void handleRotate(int8_t delta) {
  const unsigned long t = millis();
  switch (mode) {
    case Mode::Volume: {
      const int steps = accelSteps(delta) * delta;
      hid::volume(steps);
      ui::onRotate(steps, steps > 0 ? LV_SYMBOL_VOLUME_MAX : LV_SYMBOL_VOLUME_MID, steps > 0 ? "Lauter" : "Leiser");
      leds::onRotate(steps);
      Serial.printf("[%7lu] %s x%d\n", t, steps > 0 ? "Lauter" : "Leiser", abs(steps));
      break;
    }
    case Mode::Scroll: {
      const int steps = accelSteps(delta) * delta;
      const int down = config::SCROLL_REVERSE ? -steps : steps;
      hid::scroll(down);
      ui::onRotate(steps, down > 0 ? LV_SYMBOL_DOWN : LV_SYMBOL_UP, down > 0 ? "Runter" : "Hoch");
      leds::onRotate(steps);
      Serial.printf("[%7lu] Scrollen %s x%d\n", t, down > 0 ? "runter" : "hoch", abs(steps));
      break;
    }
    case Mode::Zoom: {
      // Ohne Beschleunigung: jede Rastung = eine Zoomstufe
      const int in = config::ZOOM_REVERSE ? -delta : delta;
      hid::zoom(in);
      ui::onRotate(delta, in > 0 ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS, in > 0 ? "Zoom +" : "Zoom -");
      leds::onRotate(delta);
      Serial.printf("[%7lu] Zoom %s\n", t, in > 0 ? "+" : "-");
      break;
    }
  }
}

static void handleEvent(const InputEvent &ev) {
  const unsigned long t = millis();
  switch (ev.type) {
    case InputEventType::Rotate:
      handleRotate(ev.delta);
      break;
    case InputEventType::Click:
      if (mode == Mode::Zoom) {
        hid::zoomReset();
        ui::onAction(LV_SYMBOL_REFRESH, "Zoom 100%");
        leds::onAction();
        Serial.printf("[%7lu] Zoom zuruecksetzen\n", t);
      } else {
        hid::mute();
        ui::onMute();
        leds::onMute();
        Serial.printf("[%7lu] Stumm umschalten\n", t);
      }
      break;
    case InputEventType::DoubleClick:
      hid::playPause();
      ui::onAction(LV_SYMBOL_PLAY, "Play/Pause");
      leds::onAction();
      Serial.printf("[%7lu] Play/Pause\n", t);
      break;
    case InputEventType::LongPress:
      hid::nextTrack();
      ui::onAction(LV_SYMBOL_NEXT, "Weiter");
      leds::onAction();
      Serial.printf("[%7lu] Naechster Titel\n", t);
      break;
  }
}

static void handleGesture(touch::Gesture g) {
  if (g == touch::Gesture::None) return;

  // Im Bildschirmschoner weckt jede Beruehrung nur auf
  if (ui::screensaverActive()) {
    ui::wake();
    return;
  }
  switch (g) {
    case touch::Gesture::SwipeLeft:
      setMode(nextMode(mode, +1));
      break;
    case touch::Gesture::SwipeRight:
      setMode(nextMode(mode, -1));
      break;
    case touch::Gesture::Tap:
      ui::wake();
      break;
    default:  // hoch/runter wischen: noch nicht belegt
      break;
  }
}

void setup() {
  Serial.begin(115200);
  hid::begin();
  input::begin();
  display::begin();
  touchOk = touch::begin();
  fsOk = gifs::begin();
  ui::begin();
  leds::begin();
}

void loop() {
  // Nach einem Reset meldet sich USB neu an, der Monitor verbindet sich erst spaeter.
  // Darum die Infos ausgeben, sobald ein Monitor verbunden ist, und erneut bei Eingabe von 'i'.
  static bool wasConnected = false;
  const bool connected = (bool)Serial;
  if (connected && !wasConnected) {
    delay(100);
    printSystemInfo();
  }
  wasConnected = connected;

  while (Serial.available()) {
    if (Serial.read() == 'i') {
      printSystemInfo();
    }
  }

  input::update();

  InputEvent ev;
  while (input::next(ev)) {
    handleEvent(ev);
  }
  handleGesture(touch::update());

  ui::update();
  leds::setIdle(ui::screensaverActive());
  leds::update();
}
