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
constexpr uint8_t KEY_M = 0x10;
constexpr uint8_t KEY_Q = 0x14;
constexpr uint8_t KEY_S = 0x16;
constexpr uint8_t KEY_4 = 0x21;
constexpr uint8_t KEY_ESC = 0x29;
constexpr uint8_t KEY_SPACE = 0x2C;
constexpr uint8_t KEY_F11 = 0x44;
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
    {"tint", LV_SYMBOL_TINT},           {"wifi", LV_SYMBOL_WIFI},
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

Macro make(const char *name, const char *symbolName, uint8_t modifiers, uint8_t key, uint8_t macModifiers,
           uint8_t macKey) {
  return {name, symbolName, findSymbol(symbolName), modifiers, key, macModifiers, macKey};
}

// Standard-Makros: Windows-Kuerzel und passendes Kuerzel fuer macOS (WIN = Cmd, ALT = Option)
struct Default {
  const char *name;
  const char *symbolName;
  uint8_t mods, key, macMods, macKey;
};
const Default DEFAULTS[] = {
    {"Mikrofon stumm", "audio", WIN | ALT, KEY_K, WIN | SHIFT, KEY_M},     // Teams & Co. (Windows 11) / Teams (Mac)
    {"Bildschirmfoto", "image", WIN | SHIFT, KEY_S, WIN | SHIFT, KEY_4},   // Bereich auswaehlen
    {"PC sperren", "eye_close", WIN, KEY_L, CTRL | WIN, KEY_Q},
    {"Task-Manager", "list", CTRL | SHIFT, KEY_ESC, WIN | ALT, KEY_ESC},  // Mac: "Sofort beenden"
    {"Explorer", "directory", WIN, KEY_E, WIN | ALT, KEY_SPACE},           // Mac: Finder-Suchfenster
    {"Desktop zeigen", "home", WIN, KEY_D, 0, KEY_F11},
};

// Aeltere Konfigurationsdateien haben kein Mac-Kuerzel: fuer die Kuerzel der Standard-Makros
// das passende nehmen, sonst automatisch (0/0)
void knownMacCombo(uint8_t mods, uint8_t key, uint8_t &macMods, uint8_t &macKey) {
  macMods = macKey = 0;
  for (const Default &d : DEFAULTS) {
    if (d.mods == mods && d.key == key) {
      macMods = d.macMods;
      macKey = d.macKey;
      return;
    }
  }
}

// 0x04..0xA4 = normale Tasten der Keyboard Page; 0 = nur Modifier
bool validCombo(int mods, int key) {
  return mods >= 0 && mods <= 0xFF && key >= 0 && key <= 0xA4 && (key != 0 || mods != 0);
}

std::vector<Macro> list;

}  // namespace

namespace macros {

void begin() {
  // Standard: im Uhrzeigersinn ab oben
  list.clear();
  for (const Default &d : DEFAULTS) list.push_back(make(d.name, d.symbolName, d.mods, d.key, d.macMods, d.macKey));
}

int count() {
  return list.size();
}

const Macro &get(int index) {
  return list[index];
}

void run(int index) {
  if (index < 0 || index >= count()) return;
  const Macro &m = list[index];
  if (hid::host() != hid::Host::Mac) {
    hid::combo(m.modifiers, m.key);
  } else if (m.macModifiers || m.macKey) {
    hid::combo(m.macModifiers, m.macKey);
  } else {
    hid::combo(hid::swapCtrlCmd(m.modifiers), m.key);
  }
}

void toJson(JsonArray out) {
  for (const Macro &m : list) {
    JsonObject o = out.add<JsonObject>();
    o["name"] = m.name;
    o["symbol"] = m.symbolName;
    o["mods"] = m.modifiers;
    o["key"] = m.key;
    o["mac_mods"] = m.macModifiers;  // beides 0 = automatisch (Strg <-> Cmd)
    o["mac_key"] = m.macKey;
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
    if (!validCombo(mods, key)) {
      error = "macro_key";
      return false;
    }
    uint8_t macMods, macKey;
    if (o["mac_mods"].is<int>() || o["mac_key"].is<int>()) {
      const int mm = o["mac_mods"] | 0;
      const int mk = o["mac_key"] | 0;
      if (!(mm == 0 && mk == 0) && !validCombo(mm, mk)) {
        error = "macro_key";
        return false;
      }
      macMods = mm;
      macKey = mk;
    } else {
      knownMacCombo(mods, key, macMods, macKey);
    }
    parsed.push_back({name, symbolName, symbol, (uint8_t)mods, (uint8_t)key, macMods, macKey});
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
