#pragma once

#include "mode.h"

// Oberflaeche: Aktions-Overlay mit Modus-Anzeige + Bildschirmschoner
namespace ui {

void begin();
// Regelmaessig in loop() aufrufen (LVGL + Inaktivitaets-Timer)
void update();
// true im Bildschirmschoner und im Ruhezustand (Beruehrung weckt dann nur auf);
// mit der Katze nach der Schoner-Zeit ohne Bedienung (nur fuer den LED-Effekt)
bool screensaverActive();
bool isSleeping();
// Katze ist der Startbildschirm und zu sehen: Bedienung laesst sie sichtbar, Tippen streichelt sie
bool catVisible();
void petCat();
// Laeuft der Bildschirmschoner, mit aktueller GIF-Liste neu starten (nach Aenderung am Laufwerk)
void reloadScreensaver();

// Jede der folgenden Funktionen weckt aus dem Bildschirmschoner
void setMode(Mode mode);  // Modus wechseln, Name + Symbol anzeigen
void wake();              // nur aufwecken, aktuellen Modus anzeigen
void onRotate(int steps, const char *symbol, const char *text);  // Markierung bewegen
void onAction(const char *symbol, const char *text);             // in Modusfarbe
void onMute();                                                    // in Rot
void onTransfer(int percent);  // Datei-Uebertragung der App: Fortschritt, haelt den Bildschirmschoner fern

// Einstellungsseite (USB-Laufwerk); schliesst nach config::SETTINGS_TIMEOUT_MS ohne Bedienung
bool settingsOpen();
void openSettings();
void closeSettings();
void keepAlive();  // Bedienung auf Einstellungs-/Makro-Seite: Timeout neu starten
void settingsRotate(int delta, int accel);  // Drehen: Einstellung wechseln bzw. Wert aendern (accel: Beschleunigung)
void settingsClick();               // Klick/Tippen: umschalten bzw. Bearbeiten starten/beenden
void settingsSwipe(int direction);  // Wischen: vorige/naechste Einstellung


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
