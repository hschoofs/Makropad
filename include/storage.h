#pragma once

#include <Arduino.h>

// GIF-Speicher: FAT-Dateisystem auf der Flash-Partition "storage".
// Der PC sieht ihn als USB-Laufwerk (schreibt), das Board liest ihn ueber FatFs.
// Beide nutzen dieselbe Sektor-Schicht, damit sie immer denselben Stand sehen.
namespace storage {

// Partition suchen, ggf. formatieren, FatFs einbinden und USB-Laufwerk anmelden.
// Muss VOR USB.begin() (also vor hid::begin()) aufgerufen werden.
bool begin();

// Regelmaessig in loop() aufrufen: Schreibcache sichern, nach Aenderungen durch den PC neu einbinden
void update();

bool mounted();

// USB-Laufwerk fuer den PC sichtbar machen / verbergen ("Datentraeger eingelegt" / "entnommen").
// Beim Start aus; schliesst sich nach config::DRIVE_AUTO_CLOSE_MS ohne Schreibzugriff selbst.
void setDriveEnabled(bool enabled);
bool driveEnabled();
// true, solange der PC gerade schreibt (oder kurz danach): dann keine Dateien lesen
bool busy();
// true, wenn der PC seit dem letzten Aufruf Dateien geaendert hat (setzt sich zurueck)
bool takeChanged();
// Waehrend die App eine Datei schreibt, keine freien Bloecke im Hintergrund loeschen
void holdTrim(bool hold);

// FatFs-Pfad zu einem Pfad auf dem Laufwerk, z. B. "/" -> "0:/"
String path(const char *relative);

uint32_t totalKB();
uint32_t freeKB();

}  // namespace storage
