#include "macros.h"

#include <lvgl.h>

#include <vector>

#include "config.h"
#include "hid.h"

namespace {

using namespace macros;

// HID-Usage-IDs (Keyboard Page)
constexpr uint8_t KEY_D = 0x07;
constexpr uint8_t KEY_E = 0x08;
constexpr uint8_t KEY_K = 0x0E;
constexpr uint8_t KEY_L = 0x0F;
constexpr uint8_t KEY_S = 0x16;
constexpr uint8_t KEY_ESC = 0x29;
constexpr int NAME_LIMIT = 32;  // Zeichen (Bytes) fuer den Anzeigenamen

struct SymbolEntry {
  const char *name;
  const char *symbol;
};

// Alle LVGL-Symbole, die die eingebauten Schriften enthalten
const SymbolEntry SYMBOLS[] = {
    {"audio", LV_SYMBOL_AUDIO},         {"video", LV_SYMBOL_VIDEO},
    {"list", LV_SYMBOL_LIST},           {"ok", LV_SYMBOL_OK},
    {"close", LV_SYMBOL_CLOSE},         {"power", LV_SYMBOL_POWER},
    {"settings", LV_SYMBOL_SETTINGS},   {"home", LV_SYMBOL_HOME},
    {"download", LV_SYMBOL_DOWNLOAD},   {"drive", LV_SYMBOL_DRIVE},
    {"refresh", LV_SYMBOL_REFRESH},     {"mute", LV_SYMBOL_MUTE},
    {"volume_mid", LV_SYMBOL_VOLUME_MID}, {"volume_max", LV_SYMBOL_VOLUME_MAX},
    {"image", LV_SYMBOL_IMAGE},         {"edit", LV_SYMBOL_EDIT},
    {"prev", LV_SYMBOL_PREV},           {"play", LV_SYMBOL_PLAY},
    {"pause", LV_SYMBOL_PAUSE},         {"stop", LV_SYMBOL_STOP},
    {"next", LV_SYMBOL_NEXT},           {"eject", LV_SYMBOL_EJECT},
    {"left", LV_SYMBOL_LEFT},           {"right", LV_SYMBOL_RIGHT},
    {"plus", LV_SYMBOL_PLUS},           {"minus", LV_SYMBOL_MINUS},
    {"eye_open", LV_SYMBOL_EYE_OPEN},   {"eye_close", LV_SYMBOL_EYE_CLOSE},
    {"warning", LV_SYMBOL_WARNING},     {"shuffle", LV_SYMBOL_SHUFFLE},
    {"up", LV_SYMBOL_UP},               {"down", LV_SYMBOL_DOWN},
    {"loop", LV_SYMBOL_LOOP},           {"directory", LV_SYMBOL_DIRECTORY},
    {"upload", LV_SYMBOL_UPLOAD},       {"call", LV_SYMBOL_CALL},
    {"cut", LV_SYMBOL_CUT},             {"copy", LV_SYMBOL_COPY},
    {"save", LV_SYMBOL_SAVE},           {"bars", LV_SYMBOL_BARS},
    {"envelope", LV_SYMBOL_ENVELOPE},   {"charge", LV_SYMBOL_CHARGE},
    {"paste", LV_SYMBOL_PASTE},         {"bell", LV_SYMBOL_BELL},
    {"keyboard", LV_SYMBOL_KEYBOARD},   {"gps", LV_SYMBOL_GPS},
    {"file", LV_SYMBOL_FILE},           {"wifi", LV_SYMBOL_WIFI},
    {"battery_full", LV_SYMBOL_BATTERY_FULL}, {"bluetooth", LV_SYMBOL_BLUETOOTH},
    {"trash", LV_SYMBOL_TRASH},         {"backspace", LV_SYMBOL_BACKSPACE},
    {"sd_card", LV_SYMBOL_SD_CARD},     {"new_line", LV_SYMBOL_NEW_LINE},
    {"usb", LV_SYMBOL_USB},
};

const char *findSymbol(const char *name) {
  for (const SymbolEntry &s : SYMBOLS) {
    if (strcmp(s.name, name) == 0) return s.symbol;
  }
  return nullptr;
}

Macro make(const char *name, const char *symbolName, uint8_t modifiers, uint8_t key) {
  return {name, symbolName, findSymbol(symbolName), modifiers, key};
}

std::vector<Macro> list;

}  // namespace

namespace macros {

void begin() {
  // Standard: im Uhrzeigersinn ab oben
  list = {
      make("Mikrofon stumm", "audio", WIN | ALT, KEY_K),  // Teams & Co. (Windows 11)
      make("Bildschirmfoto", "image", WIN | SHIFT, KEY_S),
      make("PC sperren", "eye_close", WIN, KEY_L),
      make("Task-Manager", "list", CTRL | SHIFT, KEY_ESC),
      make("Explorer", "directory", WIN, KEY_E),
      make("Desktop zeigen", "home", WIN, KEY_D),
  };
}

int count() {
  return list.size();
}

const Macro &get(int index) {
  return list[index];
}

void run(int index) {
  if (index < 0 || index >= count()) return;
  hid::combo(list[index].modifiers, list[index].key);
}

void toJson(JsonArray out) {
  for (const Macro &m : list) {
    JsonObject o = out.add<JsonObject>();
    o["name"] = m.name;
    o["symbol"] = m.symbolName;
    o["mods"] = m.modifiers;
    o["key"] = m.key;
  }
}

bool fromJson(JsonArrayConst in, const char *&error) {
  if (in.size() < 1 || in.size() > (size_t)config::MACRO_MAX) {
    error = "macro_count";
    return false;
  }
  std::vector<Macro> parsed;
  for (JsonObjectConst o : in) {
    const char *name = o["name"] | "";
    const char *symbolName = o["symbol"] | "";
    const int mods = o["mods"] | 0;
    const int key = o["key"] | 0;
    const char *symbol = findSymbol(symbolName);
    if (name[0] == '\0' || strlen(name) > NAME_LIMIT) {
      error = "macro_name";
      return false;
    }
    if (!symbol) {
      error = "macro_symbol";
      return false;
    }
    // 0x04..0xA4 = normale Tasten der Keyboard Page; 0 = nur Modifier
    if (mods < 0 || mods > 0xFF || key < 0 || key > 0xA4 || (key == 0 && mods == 0)) {
      error = "macro_key";
      return false;
    }
    parsed.push_back({name, symbolName, symbol, (uint8_t)mods, (uint8_t)key});
  }
  list = std::move(parsed);
  return true;
}

void symbolNames(JsonArray out) {
  for (const SymbolEntry &s : SYMBOLS) {
    out.add(s.name);
  }
}

}  // namespace macros
