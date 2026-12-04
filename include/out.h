#pragma once

#include <stddef.h>
#include <stdint.h>

// Ausgaben ueber USB-Seriell, die nie haengen bleiben.
// Serial.write() des Arduino-Kerns wartet ohne Zeitlimit, solange der PC den Port offen hat,
// aber nicht liest - dann stand die ganze Firmware. Diese Funktionen geben nach einer Frist auf
// und verwerfen den Rest.
namespace out {

// Hat ein Programm den Port geoeffnet (DTR gesetzt)?
// Bewusst nicht (bool)Serial: dessen Merker setzt der Kern nur bei einer bestimmten
// DTR/RTS-Reihenfolge, die Windows nicht immer einhaelt.
bool hostConnected();
// true, wenn alles gesendet wurde
bool write(const char *data, size_t len, uint32_t timeoutMs = 500);
// Protokollzeile (kuerzere Frist; geht im Zweifel verloren)
void printf(const char *format, ...) __attribute__((format(printf, 1, 2)));
void println(const char *text = "");

}  // namespace out
