#include <Arduino.h>
#include <LittleFS.h>
#include <esp_ota_ops.h>

#include "config.h"
#include "display.h"
#include "hid.h"
#include "input.h"
#include "leds.h"
#include "pins.h"
#include "ui.h"

// Drehgeber + Taster steuern Lautstaerke und Medien per USB-HID,
// das Display zeigt die Aktion an und nach 5 s Ruhe den Bildschirmschoner.
// Jede Aktion wird zusaetzlich im seriellen Monitor protokolliert.
// Systeminfos erscheinen, sobald der Monitor verbindet, und auf Eingabe von 'i'.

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

  // true = beim ersten Start formatieren, falls die Partition noch leer ist
  if (LittleFS.begin(true)) {
    Serial.printf("LittleFS: %lu KB gesamt, %lu KB belegt\n", (unsigned long)(LittleFS.totalBytes() / 1024),
                  (unsigned long)(LittleFS.usedBytes() / 1024));
  } else {
    Serial.println("LittleFS: FEHLER beim Einbinden");
  }
  Serial.printf("Taster:   %s\n", input::buttonRawPressed() ? "gedrueckt" : "offen");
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

static void handleEvent(const InputEvent &ev) {
  const unsigned long t = millis();
  switch (ev.type) {
    case InputEventType::Rotate: {
      const int steps = accelSteps(ev.delta) * ev.delta;
      hid::volume(steps);
      ui::onVolume(steps);
      leds::onVolume(steps);
      Serial.printf("[%7lu] %s x%d\n", t, steps > 0 ? "Lauter" : "Leiser", abs(steps));
      break;
    }
    case InputEventType::Click:
      hid::mute();
      ui::onMute();
      leds::onMute();
      Serial.printf("[%7lu] Stumm umschalten\n", t);
      break;
    case InputEventType::DoubleClick:
      hid::playPause();
      ui::onPlayPause();
      leds::onAction();
      Serial.printf("[%7lu] Play/Pause\n", t);
      break;
    case InputEventType::LongPress:
      hid::nextTrack();
      ui::onNextTrack();
      leds::onAction();
      Serial.printf("[%7lu] Naechster Titel\n", t);
      break;
  }
}

void setup() {
  Serial.begin(115200);
  hid::begin();
  input::begin();
  display::begin();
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

  ui::update();
  leds::setIdle(ui::screensaverActive());
  leds::update();
}
