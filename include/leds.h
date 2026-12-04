#pragma once

#include <stdint.h>

// LED-Ring (5x WS2812): kurze Rueckmeldungen in der Farbe des Modus,
// im Bildschirmschoner gedimmt statisch an
namespace leds {

void begin();
// Regelmaessig in loop() aufrufen (Ausblend-Animationen)
void update();

// true = Bildschirmschoner aktiv -> LEDs gedimmt statisch an
void setIdle(bool idle);
// Neu zeichnen (z. B. nach Aenderung der LED-Helligkeit in den Einstellungen)
void refresh();

void onMode(uint32_t color);  // Moduswechsel: neue Farbe, ganzer Ring leuchtet kurz auf
void onRotate(int steps);     // eine LED leuchtet auf und wandert mit der Drehrichtung
void onMute();                // ganzer Ring blitzt rot
void onAction();              // ganzer Ring blitzt in der Modusfarbe
void onColor(uint32_t color);  // ganzer Ring blitzt in einer bestimmten Farbe (z. B. Makro)

}  // namespace leds
