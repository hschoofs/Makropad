#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "mode.h"

// Belegung des Encoder-Knopfs: pro Modus je eine Aktion fuer Klick, Doppelklick und langes Druecken.
// Die externen Tasten (input::KEY_COUNT) haben dieselben Druckarten, aber eine Belegung fuer alle Modi.
// Hier stehen nur die Aktionen (Namen, Symbole, Kennungen); gespeichert wird die Belegung in settings,
// ausgefuehrt in main.cpp.
namespace buttons {

enum class Press : uint8_t { Click, Double, Long };
constexpr int PRESS_COUNT = 3;

// Aktionscode: feste Aktionen 0..FIXED_COUNT-1, Makro i = MACRO_BASE + i
enum Action : uint8_t { NONE, MUTE, MIC_MUTE, PLAY_PAUSE, NEXT, PREV, ZOOM_RESET, FIXED_COUNT };
constexpr uint8_t MACRO_BASE = 100;

uint8_t defaultAction(Mode m, Press p);
// Standard der externen Tasten: Taste 1 Klick = Play/Pause, Taste 2 Klick = Mikro stumm, sonst nichts
uint8_t defaultKeyAction(int key, Press p);
// Bekannte Aktion (bei Makros nur der Bereich, nicht ob es das Makro gerade gibt)
bool valid(uint8_t action);
bool isMacro(uint8_t action);
// Makro-Index oder -1
int macroIndex(uint8_t action);

// Auswahl im Geraetemenue: erst die festen Aktionen, dann die vorhandenen Makros
int optionCount();
int optionIndex(uint8_t action);  // -1, wenn die Aktion nicht auswaehlbar ist (z. B. Makro geloescht)
uint8_t optionAt(int index);

// Anzeigename (Makro: sein Name, gekuerzt), Pixel-Symbol und LVGL-Symbol
String name(uint8_t action);
const char *icon(uint8_t action);
const char *symbol(uint8_t action);

// Kennung fuer die App: "mute", "macro:2" ...
String id(uint8_t action);
bool parse(const char *text, uint8_t &action);
// Feste Aktionen als [{id, name}]
void actionsJson(JsonArray out);

}  // namespace buttons
