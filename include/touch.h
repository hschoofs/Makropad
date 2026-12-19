#pragma once

#include <stdint.h>

// Touch-Controller CST816D: erkennt Tippen, Wischen und langes Druecken
namespace touch {

enum class Gesture : uint8_t { None, Tap, SwipeLeft, SwipeRight, SwipeUp, SwipeDown, LongPress };

// false, wenn der Controller nicht antwortet
bool begin();
// Regelmaessig in loop() aufrufen; liefert eine Geste beim Loslassen (Langdruck schon waehrend des Haltens), sonst None
Gesture update();
// Aktueller Beruehrungspunkt (Stand der letzten Abfrage); true = Finger liegt auf
bool point(int16_t &x, int16_t &y);

}  // namespace touch
