#include "gifinfo.h"

namespace {

// Unterbloecke ueberspringen; liefert die Position hinter dem Block-Ende. 'text' sammelt den Inhalt (optional).
size_t skipSubBlocks(const uint8_t *d, size_t n, size_t p, String *text) {
  while (p < n && d[p] != 0) {
    const size_t len = d[p];
    if (text) {
      for (size_t k = 1; k <= len && p + k < n; ++k) *text += (char)d[p + k];
    }
    p += len + 1;
  }
  return p + 1;
}

}  // namespace

namespace gifinfo {

int scan(const uint8_t *d, size_t n, String *comment) {
  if (n < 13) return 0;
  size_t p = 13;
  if (d[10] & 0x80) p += 3 * (1 << ((d[10] & 7) + 1));  // globale Farbtabelle
  int images = 0;
  while (p < n) {
    const uint8_t type = d[p++];
    if (type == 0x21 && p < n) {  // Erweiterung
      const uint8_t label = d[p++];
      p = skipSubBlocks(d, n, p, label == 0xFE ? comment : nullptr);
      if (label == 0xFE && comment) *comment += ' ';
    } else if (type == 0x2C && p + 9 <= n) {  // Bild
      const uint8_t flags = d[p + 8];
      p += 9;
      if (flags & 0x80) p += 3 * (1 << ((flags & 7) + 1));  // lokale Farbtabelle
      p = skipSubBlocks(d, n, p + 1, nullptr);             // +1: LZW-Startgroesse
      ++images;
    } else {
      break;  // Ende (0x3B) oder unbekannt
    }
  }
  return images;
}

long keyValue(const String &text, const char *key) {
  const int i = text.indexOf(key);
  if (i < 0) return -1;
  return strtol(text.c_str() + i + strlen(key), nullptr, 10);
}

}  // namespace gifinfo
