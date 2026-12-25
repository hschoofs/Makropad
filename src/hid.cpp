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
constexpr uint8_t HID_0 = 0x27;
constexpr uint8_t HID_K = 0x0E;
constexpr uint8_t HID_M = 0x10;
// Modifier-Bits wie im HID-Bericht
constexpr uint8_t MOD_CTRL = 0x01;
constexpr uint8_t MOD_SHIFT = 0x02;
constexpr uint8_t MOD_ALT = 0x04;
constexpr uint8_t MOD_GUI = 0x08;  // Win bzw. Cmd

hid::Host currentHost = hid::Host::Windows;

// Strg unter Windows, Cmd auf dem Mac
uint8_t shortcutMod() {
  return currentHost == hid::Host::Mac ? MOD_GUI : MOD_CTRL;
}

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

void setHost(Host h) {
  currentHost = h;
}

Host host() {
  return currentHost;
}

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

void prevTrack() {
  tap(CONSUMER_CONTROL_SCAN_PREVIOUS);
}

void scroll(int steps) {
  wheel(-steps);  // runter scrollen = Mausrad negativ
}

void zoom(int steps) {
  // Strg (Mac: Cmd) + Ziffernblock-Plus/-Minus (Strg + Mausrad kam unter Windows nur als Scrollen an).
  // Raw-HID-Codes sind unabhaengig vom Tastaturlayout.
  const uint8_t key = steps > 0 ? HID_KEYPAD_PLUS : HID_KEYPAD_MINUS;
  for (int i = abs(steps); i > 0; --i) {
    combo(shortcutMod(), key);
  }
}

void zoomReset() {
  combo(shortcutMod(), HID_0);
}

void micMute() {
  if (currentHost == Host::Mac) {
    combo(MOD_GUI | MOD_SHIFT, HID_M);
  } else {
    combo(MOD_GUI | MOD_ALT, HID_K);
  }
}

const char *micMuteText() {
  return currentHost == Host::Mac ? "Cmd+Umschalt+M" : "Win+Alt+K";
}

uint8_t swapCtrlCmd(uint8_t modifiers) {
  // Bit 0 <-> 3 (links), Bit 4 <-> 7 (rechts)
  const uint8_t ctrl = modifiers & 0x11;
  const uint8_t gui = modifiers & 0x88;
  return (modifiers & ~0x99) | (ctrl << 3) | (gui >> 3);
}

void combo(uint8_t modifiers, uint8_t key) {
  for (int bit = 0; bit < 8; ++bit) {
    if (modifiers & (1 << bit)) {
      keyboard.pressRaw(0xE0 + bit);  // 0xE0..0xE7 = linke/rechte Modifier-Tasten
    }
  }
  delay(10);  // manche Programme erwarten die Modifier vor der eigentlichen Taste
  keyboard.pressRaw(key);
  delay(10);
  keyboard.releaseAll();
}

}  // namespace hid
