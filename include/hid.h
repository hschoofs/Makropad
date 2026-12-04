#pragma once

#include <stdint.h>

// USB-Mediensteuerung (HID Consumer Control)
namespace hid {

void begin();
// true, wenn der PC das Geraet als USB-Geraet eingebunden hat
bool connected();

// steps > 0: lauter, steps < 0: leiser (je Schritt ein Tastendruck, unter Windows 2 %)
void volume(int steps);
void mute();
void playPause();
void nextTrack();

}  // namespace hid
