#pragma once

#include "mode.h"

// Oberflaeche: Aktions-Overlay mit Modus-Anzeige + Bildschirmschoner
namespace ui {

void begin();
// Regelmaessig in loop() aufrufen (LVGL + Inaktivitaets-Timer)
void update();
// true im GIF-Schoner und im Standby (Beruehrung weckt dann nur auf; LEDs zeigen den Standby-Effekt)
bool screensaverActive();
bool isSleeping();
// Katze ist der Startbildschirm und zu sehen: Bedienung laesst sie sichtbar, Tippen streichelt sie
bool catVisible();
void petCat();
void feedPet();  // Langdruck auf das Tier
// Laeuft der Bildschirmschoner, mit aktueller GIF-Liste neu starten (nach Aenderung am Laufwerk)
void reloadScreensaver();

// Jede der folgenden Funktionen weckt aus dem Bildschirmschoner
void setMode(Mode mode);  // Modus wechseln, Name + Symbol anzeigen
void wake();              // nur aufwecken, aktuellen Modus anzeigen
void onRotate(int steps, const char *symbol, const char *text);  // Markierung bewegen
void onAction(const char *symbol, const char *text);             // in Modusfarbe
void onAction(const char *symbol, const char *text, uint32_t rgb);  // in eigener Farbe (z. B. Makro)
void onMute();                                                    // in Rot
void onMicMute();                                                 // Mikrofon umgeschaltet, in Rot
void onTransfer(int percent);  // Datei-Uebertragung der App: Fortschritt, haelt den Bildschirmschoner fern
void onUpdate(int percent);    // Firmware-Update: Fortschritt wie onTransfer, -1 = "Neustart"

// Geraetemenue (siehe menu.h); schliesst nach config::SETTINGS_TIMEOUT_MS ohne Bedienung
bool settingsOpen();
void openSettings();
void closeSettings();
void keepAlive();  // Bedienung auf Einstellungs-/Makro-Seite: Timeout neu starten
void settingsRotate(int delta, int accel);  // Drehen: Auswahl wechseln bzw. Wert aendern (accel: Beschleunigung)
void settingsClick();                       // Klick: oeffnen, umschalten, bearbeiten, bestaetigen
void settingsBack();                        // eine Ebene zurueck (im Ring: schliessen)
void settingsTap(int x, int y);             // Tippen an dieser Stelle


// Makro-Seite; schliesst nach config::MACRO_TIMEOUT_MS ohne Bedienung
bool macrosOpen();
void openMacros();
void closeMacros();
void macrosRotate(int delta);    // Auswahl wechseln
int macrosSelected();            // aktuell ausgewaehltes Makro
int macrosHitTest(int x, int y);  // Taste an dieser Stelle (waehlt sie aus) oder -1
void macroExecuted(int index);
void reloadMacros();             // nach Aenderung der Makros (App) neu aufbauen   // Rueckmeldung "Ausgefuehrt" anzeigen

}  // namespace ui
