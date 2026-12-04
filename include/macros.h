#pragma once

#include <stdint.h>

// Tastenkombinationen fuer die Makro-Seite (spaeter aus der Konfigurations-App)
namespace macros {

// Modifier-Bits wie im HID-Tastaturbericht
constexpr uint8_t CTRL = 0x01;
constexpr uint8_t SHIFT = 0x02;
constexpr uint8_t ALT = 0x04;
constexpr uint8_t WIN = 0x08;

struct Macro {
  const char *name;    // Anzeigename (Umlaute erlaubt)
  const char *symbol;  // LVGL-Symbol
  uint8_t modifiers;   // Kombination aus CTRL/SHIFT/ALT/WIN
  uint8_t key;         // HID-Usage-ID (Keyboard Page), unabhaengig vom Tastaturlayout
};

int count();
const Macro &get(int index);
// Sendet die Tastenkombination an den PC
void run(int index);

}  // namespace macros
