#include "buttons.h"

#include <lvgl.h>

#include "config.h"
#include "macros.h"

namespace {

struct FixedAction {
  const char *id;
  const char *name;
  const char *icon;
  const char *symbol;
};

// Reihenfolge = buttons::Action
const FixedAction FIXED[buttons::FIXED_COUNT] = {
    {"none", "Nichts", "close", LV_SYMBOL_CLOSE},
    {"mute", "Ton stumm", "volume_off", LV_SYMBOL_MUTE},
    {"mic_mute", "Mikro stumm", "mic_off", LV_SYMBOL_MUTE},
    {"play_pause", "Play/Pause", "play_pause", LV_SYMBOL_PLAY},
    {"next", "Titel weiter", "next", LV_SYMBOL_NEXT},
    {"prev", "Titel zurück", "undo", LV_SYMBOL_PREV},
    {"zoom_reset", "Zoom 100 %", "search", LV_SYMBOL_REFRESH},
};

constexpr const char *MACRO_PREFIX = "macro:";
constexpr int NAME_CHARS = 13;  // passt in grosser Schrift in den runden Bildschirm

// Auf hoechstens maxChars Zeichen kuerzen, ohne ein UTF-8-Zeichen zu zerschneiden
String shorten(const String &text, int maxChars) {
  int chars = 0;
  for (unsigned i = 0; i < text.length(); ++i) {
    if (((uint8_t)text[i] & 0xC0) == 0x80) continue;  // Folgebyte
    if (++chars > maxChars) return text.substring(0, i) + "...";
  }
  return text;
}

}  // namespace

namespace buttons {

uint8_t defaultAction(Mode m, Press p) {
  switch (p) {
    case Press::Click: return m == Mode::Zoom ? ZOOM_RESET : MUTE;
    case Press::Double: return PLAY_PAUSE;
    case Press::Long: return NEXT;
  }
  return NONE;
}

uint8_t defaultKeyAction(int key, Press p) {
  if (p != Press::Click) return NONE;
  return key == 0 ? PLAY_PAUSE : MIC_MUTE;
}

bool valid(uint8_t action) {
  return action < FIXED_COUNT || isMacro(action);
}

bool isMacro(uint8_t action) {
  return action >= MACRO_BASE && action < MACRO_BASE + config::MACRO_MAX;
}

int macroIndex(uint8_t action) {
  return isMacro(action) ? action - MACRO_BASE : -1;
}

int optionCount() {
  return FIXED_COUNT + macros::count();
}

int optionIndex(uint8_t action) {
  if (action < FIXED_COUNT) return action;
  const int i = macroIndex(action);
  return i >= 0 && i < macros::count() ? FIXED_COUNT + i : -1;
}

uint8_t optionAt(int index) {
  if (index < FIXED_COUNT) return index < 0 ? NONE : index;
  return MACRO_BASE + min(index - FIXED_COUNT, macros::count() - 1);
}

String name(uint8_t action) {
  if (action < FIXED_COUNT) return FIXED[action].name;
  const int i = macroIndex(action);
  if (i < 0 || i >= macros::count()) return "Makro fehlt";
  return shorten(macros::get(i).name, NAME_CHARS);
}

const char *icon(uint8_t action) {
  if (action < FIXED_COUNT) return FIXED[action].icon;
  return "keyboard";
}

const char *symbol(uint8_t action) {
  if (action < FIXED_COUNT) return FIXED[action].symbol;
  const int i = macroIndex(action);
  if (i < 0 || i >= macros::count()) return LV_SYMBOL_WARNING;
  return macros::get(i).symbol;
}

String id(uint8_t action) {
  if (action < FIXED_COUNT) return FIXED[action].id;
  if (isMacro(action)) return String(MACRO_PREFIX) + macroIndex(action);
  return FIXED[NONE].id;
}

bool parse(const char *text, uint8_t &action) {
  if (!text) return false;
  for (int i = 0; i < FIXED_COUNT; ++i) {
    if (strcmp(text, FIXED[i].id) == 0) {
      action = i;
      return true;
    }
  }
  const size_t prefix = strlen(MACRO_PREFIX);
  if (strncmp(text, MACRO_PREFIX, prefix) != 0 || !isdigit((unsigned char)text[prefix])) return false;
  const int index = atoi(text + prefix);
  if (index < 0 || index >= config::MACRO_MAX) return false;
  action = MACRO_BASE + index;
  return true;
}

void actionsJson(JsonArray out) {
  for (const FixedAction &a : FIXED) {
    JsonObject o = out.add<JsonObject>();
    o["id"] = a.id;
    o["name"] = a.name;
  }
}

}  // namespace buttons
