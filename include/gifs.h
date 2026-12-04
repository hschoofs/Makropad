#pragma once

#include <stddef.h>
#include <stdint.h>

// GIF-Dateien fuer den Bildschirmschoner (USB-Laufwerk, Ordner config::GIF_DIR)
namespace gifs {

// GIF-Liste (neu) einlesen; nach Aenderungen durch den PC erneut aufrufen
void scan();
int count();

// Laedt das naechste GIF (reihum) in den PSRAM. Der Puffer bleibt gueltig bis zum naechsten
// Aufruf von loadNext(). name zeigt auf den Dateipfad (fuer Log-Ausgaben).
bool loadNext(const uint8_t *&data, size_t &size, const char *&name);

}  // namespace gifs
