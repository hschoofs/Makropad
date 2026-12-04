#pragma once

// LED-Ring (5x WS2812): kurze Rueckmeldungen, im Bildschirmschoner gedimmt statisch an
namespace leds {

void begin();
// Regelmaessig in loop() aufrufen (Ausblend-Animationen)
void update();

// true = Bildschirmschoner aktiv -> LEDs gedimmt statisch an
void setIdle(bool idle);

void onVolume(int steps);  // eine LED leuchtet auf und wandert mit der Drehrichtung
void onMute();             // ganzer Ring blitzt rot
void onAction();           // ganzer Ring blitzt in der Akzentfarbe (Play/Pause, Weiter)

}  // namespace leds
