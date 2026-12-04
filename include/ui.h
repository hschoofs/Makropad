#pragma once

#include "mode.h"

// Oberflaeche: Aktions-Overlay mit Modus-Anzeige + Bildschirmschoner
namespace ui {

void begin();
// Regelmaessig in loop() aufrufen (LVGL + Inaktivitaets-Timer)
void update();
bool screensaverActive();

// Jede der folgenden Funktionen weckt aus dem Bildschirmschoner
void setMode(Mode mode);  // Modus wechseln, Name + Symbol anzeigen
void wake();              // nur aufwecken, aktuellen Modus anzeigen
void onRotate(int steps, const char *symbol, const char *text);  // Markierung bewegen
void onAction(const char *symbol, const char *text);             // in Modusfarbe
void onMute();                                                    // in Rot

}  // namespace ui
