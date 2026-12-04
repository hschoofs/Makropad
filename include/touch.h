#pragma once

#include <stdint.h>

// Touch-Controller CST816D: erkennt Tippen und Wischen
namespace touch {

enum class Gesture : uint8_t { None, Tap, SwipeLeft, SwipeRight, SwipeUp, SwipeDown };

// false, wenn der Controller nicht antwortet
bool begin();
// Regelmaessig in loop() aufrufen; liefert eine Geste beim Loslassen, sonst None
Gesture update();
// Aktueller Beruehrungspunkt (Stand der letzten Abfrage); true = Finger liegt auf
bool point(int16_t &x, int16_t &y);

}  // namespace touch
