#include "out.h"

#include <Arduino.h>
#include <stdarg.h>

#include "esp32-hal-tinyusb.h"

namespace {
constexpr uint32_t LOG_TIMEOUT_MS = 50;
// Liest der PC nicht mehr, nicht bei jeder Ausgabe erneut warten, sondern sofort verwerfen,
// bis wieder Platz im Sendepuffer ist
bool stalled = false;
}  // namespace

namespace out {

bool hostConnected() { return tud_cdc_n_connected(0); }

bool write(const char *data, size_t len, uint32_t timeoutMs) {
  const uint32_t start = millis();
  while (len > 0) {
    if (!hostConnected()) {
      stalled = false;
      return false;
    }
    const int space = Serial.availableForWrite();
    if (space <= 0) {
      if (stalled || millis() - start >= timeoutMs) {
        stalled = true;
        return false;
      }
      delay(1);
      continue;
    }
    stalled = false;
    // Nur so viel schreiben, wie in den Sendepuffer passt: dann blockiert Serial.write() nicht
    const size_t chunk = min<size_t>(len, space);
    const size_t sent = Serial.write(reinterpret_cast<const uint8_t *>(data), chunk);
    if (sent == 0) return false;
    data += sent;
    len -= sent;
  }
  return true;
}

void printf(const char *format, ...) {
  char buffer[256];
  va_list args;
  va_start(args, format);
  const int n = vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  if (n > 0) write(buffer, min<size_t>(n, sizeof(buffer) - 1), LOG_TIMEOUT_MS);
}

void println(const char *text) {
  write(text, strlen(text), LOG_TIMEOUT_MS);
  write("\n", 1, LOG_TIMEOUT_MS);
}

}  // namespace out
