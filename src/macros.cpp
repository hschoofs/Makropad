#include "macros.h"

#include <lvgl.h>

#include "hid.h"

namespace {

// HID-Usage-IDs (Keyboard Page)
constexpr uint8_t KEY_D = 0x07;
constexpr uint8_t KEY_E = 0x08;
constexpr uint8_t KEY_K = 0x0E;
constexpr uint8_t KEY_L = 0x0F;
constexpr uint8_t KEY_S = 0x16;
constexpr uint8_t KEY_ESC = 0x29;

using namespace macros;

// Reihenfolge = im Uhrzeigersinn ab oben
const Macro MACROS[] = {
    {"Mikrofon stumm", LV_SYMBOL_AUDIO, WIN | ALT, KEY_K},  // Teams & Co. (Windows 11)
    {"Bildschirmfoto", LV_SYMBOL_IMAGE, WIN | SHIFT, KEY_S},
    {"PC sperren", LV_SYMBOL_EYE_CLOSE, WIN, KEY_L},
    {"Task-Manager", LV_SYMBOL_LIST, CTRL | SHIFT, KEY_ESC},
    {"Explorer", LV_SYMBOL_DIRECTORY, WIN, KEY_E},
    {"Desktop zeigen", LV_SYMBOL_HOME, WIN, KEY_D},
};
constexpr int MACRO_COUNT = sizeof(MACROS) / sizeof(MACROS[0]);

}  // namespace

namespace macros {

int count() {
  return MACRO_COUNT;
}

const Macro &get(int index) {
  return MACROS[index];
}

void run(int index) {
  if (index < 0 || index >= MACRO_COUNT) return;
  hid::combo(MACROS[index].modifiers, MACROS[index].key);
}

}  // namespace macros
