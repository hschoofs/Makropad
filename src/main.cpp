#include <Arduino.h>
#include <esp_ota_ops.h>

#include "config.h"
#include "out.h"
#include "display.h"
#include "gifs.h"
#include "hid.h"
#include "input.h"
#include "devconfig.h"
#include "leds.h"
#include "applink.h"
#include "background.h"
#include "buttons.h"
#include "macros.h"
#include "ota.h"
#include "mode.h"
#include "pet.h"
#include "pets.h"
#include "petcare.h"
#include "pins.h"
#include "settings.h"
#include "storage.h"
#include "touch.h"
#include "ui.h"

// Drehgeber + Taster steuern je nach Modus Lautstaerke, Scrollen oder Zoom per USB-HID,
// Wischen auf dem Display wechselt den Modus. Das Display zeigt die Aktion an
// und nach einer einstellbaren Ruhezeit den Bildschirmschoner.
// Nach unten wischen oeffnet die Einstellungen, nach oben wischen die Makro-Seite.
// Jede Aktion wird zusaetzlich im seriellen Monitor protokolliert.
// Systeminfos erscheinen, sobald der Monitor verbindet, und auf Eingabe von 'i'.

static Mode mode = Mode::Volume;
static bool touchOk = false;

static void printSystemInfo() {
  out::println();
  out::printf("=== Makropad %s ===\n", config::FIRMWARE_VERSION);
  out::printf("Chip:     %s Rev %d, %d Kerne, %lu MHz\n", ESP.getChipModel(), ESP.getChipRevision(),
                ESP.getChipCores(), (unsigned long)ESP.getCpuFreqMHz());
  out::printf("Flash:    %lu MB\n", (unsigned long)(ESP.getFlashChipSize() / (1024 * 1024)));
  out::printf("PSRAM:    %lu KB (frei: %lu KB)\n", (unsigned long)(ESP.getPsramSize() / 1024),
                (unsigned long)(ESP.getFreePsram() / 1024));
  out::printf("Heap:     %lu KB frei\n", (unsigned long)(ESP.getFreeHeap() / 1024));
  const esp_partition_t *app = esp_ota_get_running_partition();
  out::printf("Sketch:   %lu KB von %lu KB (%s%s)\n", (unsigned long)(ESP.getSketchSize() / 1024),
                (unsigned long)(app->size / 1024), app->label, ota::pending() ? ", auf Probe" : "");

  if (storage::mounted()) {
    out::printf("Laufwerk: %lu KB gesamt, %lu KB frei\n", (unsigned long)storage::totalKB(),
                  (unsigned long)storage::freeKB());
  } else {
    out::println("Laufwerk: FEHLER beim Einbinden");
  }
  out::printf("GIFs:     %d\n", gifs::count());
  out::printf("Taster:   %s\n", input::buttonRawPressed() ? "gedrueckt" : "offen");
  for (int k = 0; k < input::KEY_COUNT; ++k) {
    out::printf("Taste %d:  %s\n", k + 1, input::keyRawPressed(k) ? "gedrueckt" : "offen");
  }
  out::printf("Touch:    %s\n", touchOk ? "OK" : "FEHLER (Controller antwortet nicht)");
  out::printf("Modus:    %s\n", modeInfo(mode).name);
  out::printf("Makros:   %d\n", macros::count());
  out::printf("App:      %s\n", applink::appConnected() ? "verbunden" : "nicht verbunden");
  out::println();
}

// Beschleunigungsstufe abhaengig von der Drehgeschwindigkeit: 0 = langsam, 1 = zuegig, 2 = schnell
static int rotationSpeed(int8_t delta) {
  static uint32_t lastAt = 0;
  static int8_t lastDelta = 0;
  const uint32_t now = millis();
  const uint32_t gap = now - lastAt;
  const bool sameDirection = delta == lastDelta;
  lastAt = now;
  lastDelta = delta;

  if (sameDirection && gap < config::VOLUME_ACCEL_FAST_MS) return 2;
  if (sameDirection && gap < config::VOLUME_ACCEL_MEDIUM_MS) return 1;
  return 0;
}

// Schritte pro Rastung fuer Lautstaerke/Scrollen
static int accelSteps(int8_t delta) {
  const int speed = rotationSpeed(delta);
  return speed == 2 ? config::VOLUME_ACCEL_FAST_STEPS : (speed == 1 ? config::VOLUME_ACCEL_MEDIUM_STEPS : 1);
}

// Schritte pro Rastung fuer stufenlose Einstellungen (Helligkeit, LEDs)
static int settingsAccel(int8_t delta) {
  const int speed = rotationSpeed(delta);
  return speed == 2 ? config::SETTINGS_ACCEL_FAST_STEPS : (speed == 1 ? config::SETTINGS_ACCEL_MEDIUM_STEPS : 1);
}


static void runMacro(int index) {
  macros::run(index);
  ui::macroExecuted(index);
  leds::onColor(settings::get().macroColor);
  out::printf("[%7lu] Makro: %s\n", millis(), macros::get(index).name.c_str());
}

// Aktion des Encoder-Knopfs (Belegung je Modus) oder einer externen Taste, siehe buttons.h
static void runAction(uint8_t action) {
  const unsigned long t = millis();
  switch (action) {
    case buttons::NONE:
      ui::wake();
      break;
    case buttons::MUTE:
      hid::mute();
      ui::onMute();
      leds::onMute();
      out::printf("[%7lu] Stumm umschalten\n", t);
      break;
    case buttons::MIC_MUTE:
      // Windows 11: Stummschalten in Anrufen (Teams & Co.); fuer andere Programme ein Makro belegen
      hid::combo(macros::WIN | macros::ALT, 0x0E /* K */);
      ui::onMicMute();
      leds::onMute();
      out::printf("[%7lu] Mikrofon umschalten\n", t);
      break;
    case buttons::PLAY_PAUSE:
      hid::playPause();
      ui::onAction(LV_SYMBOL_PLAY, "Play/Pause");
      leds::onAction();
      out::printf("[%7lu] Play/Pause\n", t);
      break;
    case buttons::NEXT:
      hid::nextTrack();
      ui::onAction(LV_SYMBOL_NEXT, "Weiter");
      leds::onAction();
      out::printf("[%7lu] Naechster Titel\n", t);
      break;
    case buttons::PREV:
      hid::prevTrack();
      ui::onAction(LV_SYMBOL_PREV, "Zurück");
      leds::onAction();
      out::printf("[%7lu] Vorheriger Titel\n", t);
      break;
    case buttons::ZOOM_RESET:
      hid::zoomReset();
      ui::onAction(LV_SYMBOL_REFRESH, "Zoom 100%");
      leds::onAction();
      out::printf("[%7lu] Zoom zuruecksetzen\n", t);
      break;
    default: {
      const int index = buttons::macroIndex(action);
      if (index < 0 || index >= macros::count()) {
        ui::onAction(LV_SYMBOL_WARNING, "Makro fehlt");
        break;
      }
      const macros::Macro &m = macros::get(index);
      macros::run(index);
      ui::onAction(m.symbol, m.name.c_str(), settings::get().macroColor);
      leds::onColor(settings::get().macroColor);
      out::printf("[%7lu] Makro (Knopf): %s\n", t, m.name.c_str());
      break;
    }
  }
}

static void runPress(buttons::Press press) {
  runAction(settings::buttonAction(mode, press));
}

static void setMode(Mode m) {
  mode = m;
  ui::setMode(m);
  leds::onMode(m);
  out::printf("[%7lu] Modus: %s\n", millis(), modeInfo(m).name);
}

static void handleRotate(int8_t delta) {
  const unsigned long t = millis();
  switch (mode) {
    case Mode::Volume: {
      const int steps = accelSteps(delta) * delta;
      hid::volume(steps);
      ui::onRotate(steps, steps > 0 ? LV_SYMBOL_VOLUME_MAX : LV_SYMBOL_VOLUME_MID, steps > 0 ? "Lauter" : "Leiser");
      leds::onRotate(steps);
      out::printf("[%7lu] %s x%d\n", t, steps > 0 ? "Lauter" : "Leiser", abs(steps));
      break;
    }
    case Mode::Scroll: {
      const int steps = accelSteps(delta) * delta;
      const int down = settings::get().scrollReverse ? -steps : steps;
      hid::scroll(down);
      ui::onRotate(steps, down > 0 ? LV_SYMBOL_DOWN : LV_SYMBOL_UP, down > 0 ? "Runter" : "Hoch");
      leds::onRotate(steps);
      out::printf("[%7lu] Scrollen %s x%d\n", t, down > 0 ? "runter" : "hoch", abs(steps));
      break;
    }
    case Mode::Zoom: {
      // Ohne Beschleunigung: jede Rastung = eine Zoomstufe
      const int in = config::ZOOM_REVERSE ? -delta : delta;
      hid::zoom(in);
      ui::onRotate(delta, in > 0 ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS, in > 0 ? "Zoom +" : "Zoom -");
      leds::onRotate(delta);
      out::printf("[%7lu] Zoom %s\n", t, in > 0 ? "+" : "-");
      break;
    }
  }
}

// Druckart eines Tasten-Ereignisses (Rotate kommt hier nicht an)
static buttons::Press pressOf(InputEventType type) {
  return type == InputEventType::DoubleClick ? buttons::Press::Double
                                             : (type == InputEventType::LongPress ? buttons::Press::Long
                                                                                  : buttons::Press::Click);
}

static void handleEvent(const InputEvent &ev) {
  // Externe Tasten: ueberall ihre Aktion (gleiche Belegung in allen Modi), auch im Menue und auf der Makro-Seite
  if (ev.type != InputEventType::Rotate && ev.source != input::KNOB) {
    const int key = ev.source - input::KEY_1;
    if (ui::settingsOpen() || ui::macrosOpen()) ui::keepAlive();
    out::printf("[%7lu] Taste %d\n", millis(), key + 1);
    runAction(settings::keyAction(key, pressOf(ev.type)));
    return;
  }

  // Einstellungsseite: Drehen waehlt bzw. aendert, Klick schaltet bzw. bearbeitet.
  // Doppelklick/Langdruck funktionieren weiterhin (Belegung des Modus).
  if (ui::settingsOpen()) {
    ui::keepAlive();
    if (ev.type == InputEventType::Rotate) {
      ui::settingsRotate(ev.delta, settingsAccel(ev.delta));
      return;
    }
    if (ev.type == InputEventType::Click) {
      ui::settingsClick();
      return;
    }
  }

  // Makro-Seite: Drehen waehlt, Klick fuehrt aus
  if (ui::macrosOpen()) {
    ui::keepAlive();
    if (ev.type == InputEventType::Rotate) {
      ui::macrosRotate(ev.delta);
      return;
    }
    if (ev.type == InputEventType::Click) {
      runMacro(ui::macrosSelected());
      return;
    }
  }

  // Knopf: Aktion laut Belegung des aktuellen Modus
  switch (ev.type) {
    case InputEventType::Rotate:
      handleRotate(ev.delta);
      break;
    case InputEventType::Click:
      runPress(buttons::Press::Click);
      break;
    case InputEventType::DoubleClick:
      runPress(buttons::Press::Double);
      break;
    case InputEventType::LongPress:
      runPress(buttons::Press::Long);
      break;
  }
}

static void handleGesture(touch::Gesture g) {
  if (g == touch::Gesture::None) return;

  // Geraetemenue: nach oben wischen schliesst, nach rechts wischen geht eine Ebene zurueck, Tippen waehlt/klickt
  if (ui::settingsOpen()) {
    if (g == touch::Gesture::SwipeUp) {
      ui::closeSettings();
    } else if (g == touch::Gesture::Tap) {
      int16_t x, y;
      touch::point(x, y);
      ui::settingsTap(x, y);
    } else if (g == touch::Gesture::SwipeRight) {
      ui::settingsBack();
    } else {
      ui::keepAlive();
    }
    return;
  }

  // Makro-Seite: nach unten wischen schliesst, Tippen auf eine Taste fuehrt sie aus
  if (ui::macrosOpen()) {
    if (g == touch::Gesture::SwipeDown) {
      ui::closeMacros();
    } else if (g == touch::Gesture::Tap) {
      int16_t x, y;
      touch::point(x, y);
      const int index = ui::macrosHitTest(x, y);
      if (index >= 0) runMacro(index);
    } else {
      ui::keepAlive();
    }
    return;
  }

  // Katze: Tippen streichelt sie, Wischen funktioniert wie gewohnt (sie bleibt sichtbar)
  if (ui::catVisible()) {
    if (g == touch::Gesture::Tap) {
      ui::petCat();
      leds::onColor(pet::ledColor());
      return;
    }
    if (g == touch::Gesture::LongPress) {
      ui::feedPet();
      return;
    }
  } else if (ui::screensaverActive()) {
    // Im Bildschirmschoner weckt jede Beruehrung nur auf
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
    case touch::Gesture::SwipeDown:
      ui::openSettings();
      break;
    case touch::Gesture::Tap:
      ui::wake();
      break;
    case touch::Gesture::SwipeUp:
      ui::openMacros();
      break;
    case touch::Gesture::LongPress:
      ui::wake();
      break;
    default:
      break;
  }
}

void setup() {
  applink::begin();  // vor Serial.begin(): groesserer Empfangspuffer
  Serial.begin(115200);
  settings::begin();
  petcare::begin();
  storage::begin();  // vor hid::begin(): das USB-Laufwerk muss vor USB.begin() angemeldet sein
  macros::begin();
  devconfig::load();  // Makros + GIF-Status aus der Datei
  gifs::scan();
  background::scan();
  pets::scan();
  hid::begin();
  input::begin();
  display::begin();
  touchOk = touch::begin();
  ui::begin();
  leds::begin();
  settings::applyAll();
  ota::begin();
}

void loop() {
  // Nach einem Reset meldet sich USB neu an, der Monitor verbindet sich erst spaeter.
  // Darum die Infos ausgeben, sobald ein Monitor verbunden ist, und erneut bei Eingabe von 'i'.
  static bool wasConnected = false;
  const bool connected = out::hostConnected();
  if (connected && !wasConnected) {
    delay(100);
    printSystemInfo();
  }
  wasConnected = connected;

  // Nachrichten der PC-App; 'i' im seriellen Monitor -> Systeminfos
  applink::update();
  if (applink::takeInfoRequest()) {
    printSystemInfo();
  }

  // Ohne Doppelklick-Belegung kommt der Klick einer Taste sofort (keine Wartezeit)
  for (int k = 0; k < input::KEY_COUNT; ++k) {
    input::setKeyDoubleClick(k, settings::keyAction(k, buttons::Press::Double) != buttons::NONE);
  }
  input::update();

  InputEvent ev;
  while (input::next(ev)) {
    handleEvent(ev);
  }
  handleGesture(touch::update());

  storage::update();
  if (storage::takeChanged()) {
    gifs::scan();
    background::scan();
    pets::scan();
    ui::reloadScreensaver();
    out::printf("[%7lu] Laufwerk geaendert, %d GIFs\n", millis(), gifs::count());
  }

  ui::update();
  // LEDs: im Standby und im GIF-Schoner Effekt laut Einstellung "Im Standby", sonst Grundlicht + Aufleuchten
  leds::setState(ui::screensaverActive() ? leds::State::Idle : leds::State::Active);
  leds::update();
  ota::update();  // Probezeit einer neuen Firmware, Neustart nach einem Update
}
