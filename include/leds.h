#pragma once

#include <stdint.h>

#include "mode.h"

// LED-Ring (5x WS2812): kurze Rueckmeldungen in der LED-Farbe des Modus, auf Wunsch ein Grundlicht,
// im Bildschirmschoner gedimmt, atmend oder kreisend. Farben, Dauer und Verhalten: siehe settings.h
namespace leds {

enum class State : uint8_t {
  Active,  // Bedienung: Grundlicht (falls eingestellt) + Aufleuchten
  Idle,    // Bildschirmschoner: Effekt laut Einstellung
  Off,     // Ruhezustand: alles aus
};

void begin();
// Regelmaessig in loop() aufrufen (Animationen)
void update();

void setState(State state);
// Neu zeichnen (z. B. nach Aenderung von Helligkeit oder Farben)
void refresh();
// Den Effekt fuer den Bildschirmschoner kurz zeigen (beim Einstellen)
void previewIdle();

void onMode(Mode mode);       // Moduswechsel: neue Farbe, ganzer Ring leuchtet kurz auf
void onRotate(int steps);     // eine LED leuchtet auf und wandert mit der Drehrichtung
void onMute();                // ganzer Ring leuchtet in der Stumm-Farbe
void onAction();              // ganzer Ring leuchtet in der LED-Farbe
void onColor(uint32_t color);  // ganzer Ring leuchtet in einer bestimmten Farbe (z. B. Makro)

}  // namespace leds
