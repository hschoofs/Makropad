#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

// Tastenkombinationen fuer die Makro-Seite. Werden in config::CONFIG_FILE gespeichert
// und von der PC-App eingestellt; ohne Datei gelten eingebaute Standard-Makros.
namespace macros {

// Modifier-Bits wie im HID-Tastaturbericht
constexpr uint8_t CTRL = 0x01;
constexpr uint8_t SHIFT = 0x02;
constexpr uint8_t ALT = 0x04;
constexpr uint8_t WIN = 0x08;

struct Macro {
  String name;          // Anzeigename (Umlaute erlaubt)
  String symbolName;    // Symbolname fuer die App, z. B. "audio"
  const char *symbol;   // passendes LVGL-Symbol
  uint8_t modifiers;    // Kombination aus CTRL/SHIFT/ALT/WIN (+ rechte Modifier in Bit 4..7)
  uint8_t key;          // HID-Usage-ID (Keyboard Page), unabhaengig vom Tastaturlayout
  // Kuerzel fuer macOS (WIN = Cmd, ALT = Option); beides 0 = Windows-Kuerzel mit Strg <-> Cmd getauscht
  uint8_t macModifiers;
  uint8_t macKey;
};

// Standard-Makros setzen (vor dem Laden der Konfigurationsdatei)
void begin();
int count();
const Macro &get(int index);
// Sendet die Tastenkombination an den PC (Windows- oder Mac-Kuerzel, je nach hid::host())
void run(int index);

// ---------- Austausch mit Konfigurationsdatei / App ----------
void toJson(JsonArray out);
// Liste uebernehmen; false (und nichts geaendert), wenn ungueltig. error beschreibt den Grund.
bool fromJson(JsonArrayConst in, const char *&error);
// Alle bekannten Symbolnamen (fuer die Auswahl in der App)
void symbolNames(JsonArray out);

}  // namespace macros
