#pragma once

#include <stdint.h>

// USB-HID: Mediensteuerung + Maus (Mausrad) + Tastatur
namespace hid {

// System am anderen Ende: bestimmt Zoom- und Mikro-Kuerzel und welche Makro-Kuerzel gelten
enum class Host : uint8_t { Windows, Mac };
void setHost(Host h);
Host host();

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
// steps > 0: hineinzoomen (Strg bzw. Cmd + Ziffernblock-Plus), steps < 0: herauszoomen (... Ziffernblock-Minus)
void zoom(int steps);
// Zoom zuruecksetzen (Strg bzw. Cmd + 0)
void zoomReset();
// Mikrofon in Anrufen stumm: Windows 11 Win+Alt+K (Teams & Co.), macOS Cmd+Umschalt+M (Teams)
void micMute();
// Text des Mikro-Kuerzels fuer das eingestellte System, z. B. "Win+Alt+K"
const char *micMuteText();

// Tastenkombination: modifiers = Bits wie im HID-Bericht (1 Strg, 2 Umschalt, 4 Alt, 8 Win/Cmd,
// Bit 4..7 die rechten Tasten), key = HID-Usage-ID (Keyboard Page). Auf dem Mac ist Alt = Option.
void combo(uint8_t modifiers, uint8_t key);
// Windows-Kuerzel fuer den Mac: Strg und Win/Cmd tauschen (links und rechts)
uint8_t swapCtrlCmd(uint8_t modifiers);

}  // namespace hid
