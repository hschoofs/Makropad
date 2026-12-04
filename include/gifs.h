#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <stddef.h>
#include <stdint.h>

// GIF-Dateien fuer den Bildschirmschoner (Hauptverzeichnis des Speichers).
// Einzelne GIFs lassen sich deaktivieren (Liste in der Konfigurationsdatei).
namespace gifs {

// GIF-Liste (neu) einlesen; nach Aenderungen an den Dateien erneut aufrufen
void scan();
int count();         // alle GIFs
int enabledCount();  // davon aktiv

// Laedt das naechste aktive GIF (reihum) in den PSRAM. Der Puffer bleibt gueltig bis zum naechsten
// Aufruf von loadNext(). name zeigt auf den Dateipfad (fuer Log-Ausgaben).
bool loadNext(const uint8_t *&data, size_t &size, const char *&name);

// true, wenn der Dateiname als GIF taugt (keine Pfade, Endung .gif)
bool validName(const char *name);
// GIF aktivieren/deaktivieren; false, wenn es nicht existiert
bool setEnabled(const char *name, bool enabled);

// ---------- Austausch mit Konfigurationsdatei / App ----------
// [{"name", "size", "enabled"}]
void listJson(JsonArray out);
// Namen der deaktivierten GIFs (auch solche, die gerade fehlen)
void disabledJson(JsonArray out);
void setDisabled(JsonArrayConst names);

}  // namespace gifs
