#pragma once

// Oberflaeche: Aktions-Overlay + Bildschirmschoner
namespace ui {

void begin();
// Regelmaessig in loop() aufrufen (LVGL + Inaktivitaets-Timer)
void update();
bool screensaverActive();

// Rueckmeldungen auf dem Display; jede Aktion weckt aus dem Bildschirmschoner
void onVolume(int steps);
void onMute();
void onPlayPause();
void onNextTrack();

}  // namespace ui
