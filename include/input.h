#pragma once

#include <Arduino.h>

// Drehgeber + Taster: liefert fertige Bedien-Ereignisse
enum class InputEventType : uint8_t { Rotate, Click, DoubleClick, LongPress };

struct InputEvent {
  InputEventType type;
  int8_t delta;  // nur bei Rotate: +1 = rechts, -1 = links (je Rastung)
};

namespace input {

void begin();
// Regelmaessig in loop() aufrufen
void update();
// Naechstes Ereignis holen; false, wenn keins vorliegt
bool next(InputEvent &ev);
// Rohzustand des Tasters (true = gedrueckt), fuer Diagnose
bool buttonRawPressed();

}  // namespace input
