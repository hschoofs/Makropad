#pragma once

#include <stdint.h>

// USB-HID: Mediensteuerung + Maus (Mausrad) + Tastatur
namespace hid {

void begin();
// true, wenn der PC das Geraet als USB-Geraet eingebunden hat
bool connected();

// steps > 0: lauter, steps < 0: leiser (je Schritt ein Tastendruck, unter Windows 2 %)
void volume(int steps);
void mute();
void playPause();
void nextTrack();
void prevTrack();

// steps > 0: runter scrollen, steps < 0: hoch (je Schritt eine Mausrad-Rastung)
void scroll(int steps);
// steps > 0: hineinzoomen (Strg + Ziffernblock-Plus), steps < 0: herauszoomen (Strg + Ziffernblock-Minus)
void zoom(int steps);
// Zoom zuruecksetzen (Strg + 0)
void zoomReset();

// Tastenkombination: modifiers = Bits wie im HID-Bericht (1 Strg, 2 Umschalt, 4 Alt, 8 Win),
// key = HID-Usage-ID (Keyboard Page)
void combo(uint8_t modifiers, uint8_t key);

}  // namespace hid
