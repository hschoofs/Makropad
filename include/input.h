#pragma once

#include <Arduino.h>

// Drehgeber + Taster: liefert fertige Bedien-Ereignisse
enum class InputEventType : uint8_t { Rotate, Click, DoubleClick, LongPress };

namespace input {

// Herkunft eines Tasten-Ereignisses: Encoder-Knopf oder eine der externen Tasten (Taste 1 = KEY_1 ...)
constexpr uint8_t KNOB = 0;
constexpr uint8_t KEY_1 = 1;
constexpr int KEY_COUNT = 2;  // externe Tasten am I2C-Stecker

}  // namespace input

struct InputEvent {
  InputEventType type;
  int8_t delta;    // nur bei Rotate: +1 = rechts, -1 = links (je Rastung)
  uint8_t source;  // Klick/Doppelklick/Langdruck: input::KNOB oder input::KEY_1 + i
};

namespace input {

void begin();
// Regelmaessig in loop() aufrufen
void update();
// Naechstes Ereignis holen; false, wenn keins vorliegt
bool next(InputEvent &ev);
// Rohzustand des Encoder-Tasters (true = gedrueckt), fuer Diagnose
bool buttonRawPressed();
// Rohzustand einer externen Taste (0 = Taste 1), fuer Diagnose
bool keyRawPressed(int key);
// Doppelklick fuer eine externe Taste erkennen (Standard: ja). Ohne Doppelklick kommt der Klick
// sofort beim Loslassen statt erst nach der Wartezeit.
void setKeyDoubleClick(int key, bool enabled);

}  // namespace input
