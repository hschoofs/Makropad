#include "hid.h"

#include <Arduino.h>
#include <USB.h>
#include <USBHIDConsumerControl.h>
#include <USBHIDKeyboard.h>
#include <USBHIDMouse.h>

namespace {

USBHIDConsumerControl consumer;
USBHIDMouse mouse;
USBHIDKeyboard keyboard;

// HID-Usage-IDs (Keyboard/Keypad Page)
constexpr uint8_t HID_KEYPAD_MINUS = 0x56;
constexpr uint8_t HID_KEYPAD_PLUS = 0x57;

void tap(uint16_t usage) {
  consumer.press(usage);
  consumer.release();
}

// Mausrad: positiv = hoch (Windows-Konvention)
void wheel(int notches) {
  const int8_t dir = notches > 0 ? 1 : -1;
  for (int i = abs(notches); i > 0; --i) {
    mouse.move(0, 0, dir);
  }
}

}  // namespace

namespace hid {

void begin() {
  consumer.begin();
  mouse.begin();
  keyboard.begin();
  USB.manufacturerName("Makropad");
  USB.productName("Makropad");
  USB.begin();
}

bool connected() {
  return (bool)USB;
}

void volume(int steps) {
  const uint16_t usage = steps > 0 ? CONSUMER_CONTROL_VOLUME_INCREMENT : CONSUMER_CONTROL_VOLUME_DECREMENT;
  for (int i = abs(steps); i > 0; --i) {
    tap(usage);
  }
}

void mute() {
  tap(CONSUMER_CONTROL_MUTE);
}

void playPause() {
  tap(CONSUMER_CONTROL_PLAY_PAUSE);
}

void nextTrack() {
  tap(CONSUMER_CONTROL_SCAN_NEXT);
}

void scroll(int steps) {
  wheel(-steps);  // runter scrollen = Mausrad negativ
}

void zoom(int steps) {
  // Strg + Ziffernblock-Plus/-Minus (Strg + Mausrad kam unter Windows nur als Scrollen an).
  // Raw-HID-Codes sind unabhaengig vom Tastaturlayout.
  const uint8_t key = steps > 0 ? HID_KEYPAD_PLUS : HID_KEYPAD_MINUS;
  for (int i = abs(steps); i > 0; --i) {
    keyboard.press(KEY_LEFT_CTRL);
    keyboard.pressRaw(key);
    keyboard.releaseAll();
  }
}

void zoomReset() {
  keyboard.press(KEY_LEFT_CTRL);
  keyboard.press('0');
  keyboard.releaseAll();
}

}  // namespace hid
