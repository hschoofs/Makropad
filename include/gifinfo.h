#pragma once

#include <Arduino.h>

// GIF-Datei im Speicher durchgehen, ohne zu entpacken (fuer Hintergruende und Haustiere)
namespace gifinfo {

// Anzahl der Bilder; 'comment' (optional) sammelt den Text aller Kommentar-Bloecke
int scan(const uint8_t *data, size_t size, String *comment);

// Zahl hinter "key=" im Text; -1, wenn nicht vorhanden
long keyValue(const String &text, const char *key);

}  // namespace gifinfo
