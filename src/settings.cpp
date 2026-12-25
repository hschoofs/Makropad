#include "settings.h"

#include <Preferences.h>
#include <lvgl.h>

#include "config.h"
#include "display.h"
#include "gifs.h"
#include "leds.h"
#include "macros.h"
#include "pets.h"
#include "petcare.h"
#include "applink.h"
#include "background.h"
#include "storage.h"

namespace {

enum Item {
  BRIGHTNESS,
  SCREENSAVER,
  SAVER_MOTIF,
  BACKGROUND,
  PET,
  PET_STATUS,
  PET_SWAP,
  SLEEP,
  SLEEP_DIM,
  LEDS,
  LED_COLOR,
  LED_DURATION,
  LED_AMBIENT,
  LED_IDLE,
  SCROLL_DIRECTION,
  BTN_CLICK,
  BTN_DOUBLE,
  BTN_LONG,
  KEY1_CLICK,  // externe Tasten: je Taste Klick, Doppelklick, Lang (Reihenfolge wie buttons::Press)
  KEY1_DOUBLE,
  KEY1_LONG,
  KEY2_CLICK,
  KEY2_DOUBLE,
  KEY2_LONG,
  HOST_OS,
  USB_DRIVE,
  DEVICE_INFO,
  ITEM_COUNT
};

// Gruppen im Geraetemenue (Reihenfolge im Ring) und ihre Eintraege
struct Group {
  const char *name;
  const char *symbol;
  const char *icon;
  const Item *items;
  int count;
};
const Item DISPLAY_ITEMS[] = {BRIGHTNESS, SLEEP, SLEEP_DIM};
const Item MODE_ITEMS[] = {SAVER_MOTIF, PET, PET_SWAP, PET_STATUS, BACKGROUND, SCREENSAVER};
const Item LED_ITEMS[] = {LEDS, LED_COLOR, LED_DURATION, LED_AMBIENT, LED_IDLE};
const Item INPUT_ITEMS[] = {BTN_CLICK, BTN_DOUBLE, BTN_LONG, SCROLL_DIRECTION};
const Item KEY_ITEMS[] = {KEY1_CLICK, KEY1_DOUBLE, KEY1_LONG, KEY2_CLICK, KEY2_DOUBLE, KEY2_LONG};
const Item SYSTEM_ITEMS[] = {HOST_OS, USB_DRIVE, DEVICE_INFO};
#define GROUP(name, symbol, icon, items) {name, symbol, icon, items, sizeof(items) / sizeof(items[0])}
const Group GROUPS[] = {
    GROUP("Display", LV_SYMBOL_IMAGE, "monitor", DISPLAY_ITEMS),
    GROUP("Modus", LV_SYMBOL_HOME, "home_cat", MODE_ITEMS),
    GROUP("LEDs", LV_SYMBOL_CHARGE, "bulb", LED_ITEMS),
    GROUP("Bedienung", LV_SYMBOL_LOOP, "knob", INPUT_ITEMS),
    GROUP("Tasten", LV_SYMBOL_KEYBOARD, "keyboard", KEY_ITEMS),
    GROUP("System", LV_SYMBOL_SETTINGS, "gear", SYSTEM_ITEMS),
};
#undef GROUP
constexpr int GROUP_COUNT = sizeof(GROUPS) / sizeof(GROUPS[0]);

// "Schoner nach" (nur im GIF-Modus): GIF-Schoner startet, LEDs zeigen den Standby-Effekt
const uint32_t SAVER_DELAYS_MS[] = {5000, 10000, 30000, 60000, 300000, 0};
const char *const SAVER_TEXTS[] = {"5 s", "10 s", "30 s", "1 min", "5 min", "Aus"};
constexpr int SAVER_COUNT = sizeof(SAVER_DELAYS_MS) / sizeof(SAVER_DELAYS_MS[0]);

// Standby: Finn schlaeft ein, Display gedimmt oder aus, LEDs mit Standby-Effekt; ab der letzten Bedienung
const uint32_t SLEEP_DELAYS_MS[] = {60000, 300000, 900000, 1800000, 3600000, 0};
const char *const SLEEP_TEXTS[] = {"1 min", "5 min", "15 min", "30 min", "60 min", "Aus"};
constexpr int SLEEP_COUNT = sizeof(SLEEP_DELAYS_MS) / sizeof(SLEEP_DELAYS_MS[0]);
constexpr int SLEEP_DEFAULT_INDEX = 2;  // 15 min

// Tiere automatisch wechseln (das alte laeuft aus dem Bild, das neue herein)
const uint32_t PET_SWAP_MS[] = {0, 900000, 1800000, 3600000, 7200000, 14400000};
const char *const PET_SWAP_TEXTS[] = {"Aus", "15 min", "30 min", "1 h", "2 h", "4 h"};
constexpr int PET_SWAP_COUNT = sizeof(PET_SWAP_MS) / sizeof(PET_SWAP_MS[0]);

constexpr int BRIGHTNESS_MIN = 5;  // darunter ist das Display praktisch schwarz
constexpr int DIM_BRIGHTNESS = 10;  // gedimmter Ruhezustand

// Dauer des Aufleuchtens
const uint16_t FLASH_MS[] = {200, 300, 500, 800, 1200, 2000};
const char *const FLASH_TEXTS[] = {"0,2 s", "0,3 s", "0,5 s", "0,8 s", "1,2 s", "2 s"};
constexpr int FLASH_COUNT = sizeof(FLASH_MS) / sizeof(FLASH_MS[0]);
constexpr int FLASH_DEFAULT_INDEX = 2;

// Grundlicht: Anteil der LED-Helligkeit
const uint8_t AMBIENT_SHARES[settings::LED_AMBIENT_COUNT] = {0, 12, 40, 100};
const char *const AMBIENT_TEXTS[settings::LED_AMBIENT_COUNT] = {"Aus", "Schwach", "Mittel", "Hell"};

const char *const IDLE_TEXTS[settings::LED_IDLE_COUNT] = {"Aus", "Gedimmt", "Atmen", "Kreisen"};

// Feste LED-Farben zur Auswahl am Geraet (in der App ist jede Farbe moeglich)
struct NamedColor {
  const char *name;
  uint32_t rgb;
};
const NamedColor PALETTE[] = {
    {"Rot", 0xE5484D},  {"Orange", 0xF76B15}, {"Gelb", 0xFFC53D}, {"Grün", 0x2EBD59}, {"Türkis", 0x00C2D1},
    {"Blau", 0x3E63DD}, {"Lila", 0x8E4EC6},   {"Pink", 0xD6409F}, {"Weiß", 0xFFFFFF},
};
constexpr int PALETTE_COUNT = sizeof(PALETTE) / sizeof(PALETTE[0]);

settings::Values values = {
    config::DISPLAY_BRIGHTNESS,
    config::LED_DEFAULT_LEVEL,
    2,  // 30 s
    settings::SaverMotif::Cat,  // Standard: Finn
    SLEEP_DEFAULT_INDEX,
    false,
    config::SCROLL_REVERSE,
    {modeInfo(Mode::Volume).color, modeInfo(Mode::Scroll).color, modeInfo(Mode::Zoom).color},
    false,
    0x3E63DD,
    config::LED_COLOR_MUTE,
    config::MACRO_COLOR,
    FLASH_DEFAULT_INDEX,
    0,
    settings::LedIdle::Dim,
    "",
    "",  // eingebauter Finn
    {},  // Knopf-Belegung: Standard in begin()
    0,   // Tiere nicht automatisch wechseln
    {},  // Tasten-Belegung: Standard in begin()
    hid::Host::Windows,
};
Mode menuMode = Mode::Volume;
bool unsaved = false;
Preferences prefs;

int clampInt(int v, int lo, int hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

uint32_t clampColor(uint32_t rgb) {
  return rgb & 0xFFFFFF;
}

// Index der Stufe, die am naechsten an 'seconds' liegt (0 = aus passt nur genau)
int nearestIndex(const uint32_t *delaysMs, int count, uint32_t seconds) {
  int best = 0;
  uint32_t bestDiff = UINT32_MAX;
  for (int i = 0; i < count; ++i) {
    const uint32_t s = delaysMs[i] / 1000;
    if ((s == 0) != (seconds == 0)) continue;
    const uint32_t diff = s > seconds ? s - seconds : seconds - s;
    if (diff < bestDiff) {
      bestDiff = diff;
      best = i;
    }
  }
  return best;
}

int nearestFlash(uint32_t ms) {
  int best = 0;
  for (int i = 1; i < FLASH_COUNT; ++i) {
    if (abs((int)FLASH_MS[i] - (int)ms) < abs((int)FLASH_MS[best] - (int)ms)) best = i;
  }
  return best;
}

void addOptions(JsonArray out, const uint32_t *delaysMs, int count) {
  for (int i = 0; i < count; ++i) {
    out.add(delaysMs[i] / 1000);
  }
}

// Auswahl der LED-Farbe am Geraet: 0 = Modusfarbe, 1.. = Palette; -1 = eigene Farbe aus der App
int colorChoice() {
  if (!values.ledFixed) return 0;
  for (int i = 0; i < PALETTE_COUNT; ++i) {
    if (PALETTE[i].rgb == values.ledColor) return i + 1;
  }
  return -1;
}

bool isKey(int item) {
  return item >= KEY1_CLICK && item <= KEY2_LONG;
}

// Knopf- oder Tasten-Belegung (beides: Aktion waehlen)
bool isButton(Item item) {
  return item == BTN_CLICK || item == BTN_DOUBLE || item == BTN_LONG || isKey(item);
}

// Externe Taste eines Menue-Eintrags (0 = Taste 1)
int keyOf(int item) {
  return (item - KEY1_CLICK) / buttons::PRESS_COUNT;
}

// Belegung, die ein Menue-Eintrag zeigt (Knopf: Modus, aus dem das Menue geoeffnet wurde)
uint8_t &buttonSlot(int item) {
  if (isKey(item)) {
    const int i = item - KEY1_CLICK;
    return values.keys[i / buttons::PRESS_COUNT][i % buttons::PRESS_COUNT];
  }
  const int press = item == BTN_CLICK ? 0 : (item == BTN_DOUBLE ? 1 : 2);
  return values.buttons[static_cast<int>(menuMode)][press];
}

// Belegung als JSON: {click, double, long} mit Kennungen ("mute", "macro:2" ...)
const char *const PRESS_KEYS[buttons::PRESS_COUNT] = {"click", "double", "long"};

void pressesToJson(JsonObject o, const uint8_t (&row)[buttons::PRESS_COUNT]) {
  for (int p = 0; p < buttons::PRESS_COUNT; ++p) o[PRESS_KEYS[p]] = buttons::id(row[p]);
}

void pressesFromJson(JsonVariantConst in, uint8_t (&row)[buttons::PRESS_COUNT]) {
  for (int p = 0; p < buttons::PRESS_COUNT; ++p) {
    uint8_t action;
    if (buttons::parse(in[PRESS_KEYS[p]] | (const char *)nullptr, action)) row[p] = action;
  }
}

bool cat() {
  return values.saverMotif == settings::SaverMotif::Cat;
}

// Eintraege, die mit den anderen Einstellungen nichts bewirken, werden im Menue ausgeblendet
// Tiere fuer den Wechsel: "" = eingebauter Finn, dann die Ordner (ausser einem Ordner mit Finn selbst)
int swapList(const char **out, int max) {
  int n = 0;
  if (n < max) out[n++] = "";
  for (int i = 0; i < pets::count() && n < max; ++i) {
    if (strcasecmp(pets::name(i), "Finn") == 0) continue;
    out[n++] = pets::folder(i);
  }
  return n;
}

bool visible(Item item) {
  switch (item) {
    case PET_SWAP: {
      const char *list[2];
      return cat() && swapList(list, 2) > 1;
    }
    case BACKGROUND: return cat();
    case PET: return cat();
    case PET_STATUS: return cat();
    case SCREENSAVER: return !cat();  // mit Finn gibt es keinen Schoner, nur den Standby
    case SLEEP_DIM: return SLEEP_DELAYS_MS[values.sleepIndex] != 0;
    default: return true;
  }
}

// Auswahl des Hintergrunds: 0 = keiner, 1.. = Datei; -1 = gespeicherte Datei fehlt gerade
int backgroundChoice() {
  if (!values.background[0]) return 0;
  for (int i = 0; i < background::count(); ++i) {
    if (strcasecmp(background::fileName(i), values.background) == 0) return i + 1;
  }
  return -1;
}

// Auswahl des Tiers: 0 = eingebauter Finn, 1.. = Ordner; -1 = gespeicherter Ordner fehlt gerade
int petChoice() {
  if (!values.pet[0]) return 0;
  for (int i = 0; i < pets::count(); ++i) {
    if (strcasecmp(pets::folder(i), values.pet) == 0) return i + 1;
  }
  return -1;
}

void setPet(const char *folder) {
  strlcpy(values.pet, folder, sizeof(values.pet));
  pets::select(values.pet);
}

// Name des Tiers fuer Hinweise ("Finn schläft ein")
const char *petName() {
  return pets::currentName();
}

void setBackground(const char *name) {
  strlcpy(values.background, name, sizeof(values.background));
  background::select(values.background);
}

}  // namespace

namespace settings {

int groupCount() {
  return GROUP_COUNT;
}

const char *groupName(int group) {
  return group >= 0 && group < GROUP_COUNT ? GROUPS[group].name : "";
}

const char *groupSymbol(int group) {
  return group >= 0 && group < GROUP_COUNT ? GROUPS[group].symbol : "";
}

const char *groupIcon(int group) {
  return group >= 0 && group < GROUP_COUNT ? GROUPS[group].icon : "";
}

int groupSize(int group) {
  if (group < 0 || group >= GROUP_COUNT) return 0;
  int n = 0;
  for (int i = 0; i < GROUPS[group].count; ++i) {
    if (visible(GROUPS[group].items[i])) ++n;
  }
  return n;
}

int groupItem(int group, int index) {
  if (group < 0 || group >= GROUP_COUNT || index < 0) return -1;
  for (int i = 0; i < GROUPS[group].count; ++i) {
    if (!visible(GROUPS[group].items[i])) continue;
    if (index-- == 0) return GROUPS[group].items[i];
  }
  return -1;
}

void begin() {
  prefs.begin("makropad", true);
  values.brightness = clampInt(prefs.getUChar("bright", values.brightness), BRIGHTNESS_MIN, 100);
  values.ledLevel = clampInt(prefs.getUChar("led", values.ledLevel), 0, 100);
  values.saverIndex = clampInt(prefs.getUChar("saver", values.saverIndex), 0, SAVER_COUNT - 1);
  values.saverMotif =
      (SaverMotif)clampInt(prefs.getUChar("savermotif", (uint8_t)values.saverMotif), 0, SAVER_MOTIF_COUNT - 1);
  values.sleepIndex = clampInt(prefs.getUChar("sleep", values.sleepIndex), 0, SLEEP_COUNT - 1);
  values.sleepDim = prefs.getBool("sleepdim", values.sleepDim);
  values.scrollReverse = prefs.getBool("scrollrev", values.scrollReverse);
  char key[8];
  for (int m = 0; m < MODE_COUNT; ++m) {
    snprintf(key, sizeof(key), "mcol%d", m);
    values.modeColors[m] = clampColor(prefs.getUInt(key, values.modeColors[m]));
  }
  values.ledFixed = prefs.getBool("ledfixed", values.ledFixed);
  values.ledColor = clampColor(prefs.getUInt("ledcol", values.ledColor));
  values.muteColor = clampColor(prefs.getUInt("mutecol", values.muteColor));
  values.macroColor = clampColor(prefs.getUInt("macrocol", values.macroColor));
  values.flashIndex = clampInt(prefs.getUChar("ledflash", values.flashIndex), 0, FLASH_COUNT - 1);
  values.ambientIndex = clampInt(prefs.getUChar("ledambient", values.ambientIndex), 0, LED_AMBIENT_COUNT - 1);
  values.ledIdle = (LedIdle)clampInt(prefs.getUChar("ledidle", (uint8_t)values.ledIdle), 0, LED_IDLE_COUNT - 1);
  prefs.getString("bg", values.background, sizeof(values.background));
  for (int m = 0; m < MODE_COUNT; ++m) {
    for (int p = 0; p < buttons::PRESS_COUNT; ++p) {
      values.buttons[m][p] = buttons::defaultAction(static_cast<Mode>(m), static_cast<buttons::Press>(p));
    }
  }
  uint8_t stored[MODE_COUNT * buttons::PRESS_COUNT];
  if (prefs.getBytes("buttons", stored, sizeof(stored)) == sizeof(stored)) {
    for (int i = 0; i < (int)sizeof(stored); ++i) {
      if (buttons::valid(stored[i])) values.buttons[i / buttons::PRESS_COUNT][i % buttons::PRESS_COUNT] = stored[i];
    }
  }
  for (int k = 0; k < input::KEY_COUNT; ++k) {
    for (int p = 0; p < buttons::PRESS_COUNT; ++p) {
      values.keys[k][p] = buttons::defaultKeyAction(k, static_cast<buttons::Press>(p));
    }
  }
  uint8_t storedKeys[input::KEY_COUNT * buttons::PRESS_COUNT];
  if (prefs.getBytes("keys", storedKeys, sizeof(storedKeys)) == sizeof(storedKeys)) {
    for (int i = 0; i < (int)sizeof(storedKeys); ++i) {
      if (buttons::valid(storedKeys[i])) values.keys[i / buttons::PRESS_COUNT][i % buttons::PRESS_COUNT] = storedKeys[i];
    }
  }
  if (values.background[0] && !background::validName(values.background)) values.background[0] = '\0';
  prefs.getString("pet", values.pet, sizeof(values.pet));
  if (values.pet[0] && !pets::validFolder(values.pet)) values.pet[0] = '\0';
  values.petSwapIndex = clampInt(prefs.getUChar("petswap", values.petSwapIndex), 0, PET_SWAP_COUNT - 1);
  values.host = prefs.getUChar("hostos", 0) == 1 ? hid::Host::Mac : hid::Host::Windows;
  hid::setHost(values.host);
  prefs.end();
}

void applyAll() {
  display::setBrightness(values.brightness);
  leds::refresh();
  background::select(values.background);
  pets::select(values.pet);
}

const Values &get() {
  return values;
}

uint32_t screensaverDelayMs() {
  return SAVER_DELAYS_MS[values.saverIndex];
}

uint32_t sleepDelayMs() {
  return SLEEP_DELAYS_MS[values.sleepIndex];
}

uint32_t petSwapMs() {
  return PET_SWAP_MS[values.petSwapIndex];
}

bool nextPet() {
  const char *list[17];
  const int n = swapList(list, 17);
  if (n < 2) return false;
  int current = 0;  // Ordner-Finn oder fehlender Ordner: wie der eingebaute Finn
  for (int i = 1; i < n; ++i) {
    if (strcasecmp(list[i], values.pet) == 0) current = i;
  }
  setPet(list[(current + 1) % n]);
  unsaved = true;
  save();
  return true;
}

uint8_t dimBrightness() {
  return min<int>(DIM_BRIGHTNESS, values.brightness);
}

uint32_t modeColor(Mode m) {
  return values.modeColors[static_cast<int>(m)];
}

uint32_t ledColor(Mode m) {
  return values.ledFixed ? values.ledColor : modeColor(m);
}

uint16_t ledFlashMs() {
  return FLASH_MS[values.flashIndex];
}

uint8_t ledAmbientShare() {
  return AMBIENT_SHARES[values.ambientIndex];
}

uint8_t buttonAction(Mode m, buttons::Press p) {
  return values.buttons[static_cast<int>(m)][static_cast<int>(p)];
}

uint8_t keyAction(int key, buttons::Press p) {
  if (key < 0 || key >= input::KEY_COUNT) return buttons::NONE;
  return values.keys[key][static_cast<int>(p)];
}

void remapMacros(JsonArrayConst newIndex) {
  bool changed = false;
  auto remap = [&](uint8_t &action) {
    const int old = buttons::macroIndex(action);
    if (old < 0 || old >= (int)newIndex.size()) return;
    const int target = newIndex[old] | -1;
    const uint8_t next = target >= 0 && target < config::MACRO_MAX ? buttons::MACRO_BASE + target : buttons::NONE;
    if (next != action) {
      action = next;
      changed = true;
    }
  };
  for (auto &row : values.buttons) {
    for (uint8_t &action : row) remap(action);
  }
  for (auto &row : values.keys) {
    for (uint8_t &action : row) remap(action);
  }
  if (changed) {
    unsaved = true;
    save();
  }
}

void setMenuMode(Mode m) {
  menuMode = m;
}

int count() {
  return ITEM_COUNT;
}

const char *name(int item) {
  switch (item) {
    case BRIGHTNESS: return "Helligkeit";
    case SCREENSAVER: return "Schoner nach";
    case SAVER_MOTIF: return "Modus";
    case BACKGROUND: return "Hintergrund";
    case PET: return "Haustier";
    case PET_STATUS: return "Laune";
    case PET_SWAP: return "Tier wechseln";
    case SLEEP: return "Standby nach";
    case SLEEP_DIM: return "Im Standby";
    case LEDS: return "Helligkeit";
    case LED_COLOR: return "Farbe";
    case LED_DURATION: return "Aufleuchten";
    case LED_AMBIENT: return "Grundlicht";
    case LED_IDLE: return "Im Standby";
    case SCROLL_DIRECTION: return "Scrollrichtung";
    case BTN_CLICK:
    case KEY1_CLICK:
    case KEY2_CLICK: return "Klick";
    case BTN_DOUBLE:
    case KEY1_DOUBLE:
    case KEY2_DOUBLE: return "Doppelklick";
    case BTN_LONG:
    case KEY1_LONG:
    case KEY2_LONG: return "Lang drücken";
    case HOST_OS: return "System";
    case USB_DRIVE: return "USB-Laufwerk";
    case DEVICE_INFO: return "Geräteinfo";
  }
  return "";
}

const char *symbol(int item) {
  switch (item) {
    case BRIGHTNESS: return LV_SYMBOL_IMAGE;
    case SCREENSAVER: return LV_SYMBOL_PLAY;
    case SAVER_MOTIF: return LV_SYMBOL_HOME;
    case BACKGROUND: return LV_SYMBOL_DIRECTORY;
    case PET: return LV_SYMBOL_HOME;
    case PET_STATUS: return LV_SYMBOL_OK;
    case PET_SWAP: return LV_SYMBOL_SHUFFLE;
    case SLEEP: return LV_SYMBOL_POWER;
    case SLEEP_DIM: return LV_SYMBOL_EYE_CLOSE;
    case LEDS: return LV_SYMBOL_CHARGE;
    case LED_COLOR: return LV_SYMBOL_TINT;
    case LED_DURATION: return LV_SYMBOL_LOOP;
    case LED_AMBIENT: return LV_SYMBOL_EYE_OPEN;
    case LED_IDLE: return LV_SYMBOL_SHUFFLE;
    case SCROLL_DIRECTION: return LV_SYMBOL_UP LV_SYMBOL_DOWN;
    case BTN_CLICK:
    case BTN_DOUBLE:
    case BTN_LONG:
    case KEY1_CLICK:
    case KEY1_DOUBLE:
    case KEY1_LONG:
    case KEY2_CLICK:
    case KEY2_DOUBLE:
    case KEY2_LONG: return buttons::symbol(buttonSlot(item));
    case HOST_OS: return LV_SYMBOL_HOME;
    case USB_DRIVE: return LV_SYMBOL_USB;
    case DEVICE_INFO: return LV_SYMBOL_LIST;
  }
  return "";
}

bool isContinuous(int item) {
  return item == BRIGHTNESS || item == LEDS;
}

const char *icon(int item) {
  switch (item) {
    case BRIGHTNESS: return "sun";
    case SCREENSAVER: return "hourglass";
    case SAVER_MOTIF: return "cat";
    case BACKGROUND: return "picture";
    case PET: return "paw";
    case PET_STATUS: return "heart";
    case PET_SWAP: return "hourglass";
    case SLEEP: return "moon";
    case SLEEP_DIM: return "lamp";
    case LEDS: return "bulb_rays";
    case LED_COLOR: return "palette";
    case LED_DURATION: return "stopwatch";
    case LED_AMBIENT: return "orb";
    case LED_IDLE: return "sparkles";
    case SCROLL_DIRECTION: return "updown";
    case BTN_CLICK:
    case BTN_DOUBLE:
    case BTN_LONG:
    case KEY1_CLICK:
    case KEY1_DOUBLE:
    case KEY1_LONG:
    case KEY2_CLICK:
    case KEY2_DOUBLE:
    case KEY2_LONG: return buttons::icon(buttonSlot(item));  // Symbol der gewaehlten Aktion
    case HOST_OS: return "desktop";
    case USB_DRIVE: return "usb";
    case DEVICE_INFO: return "info";
  }
  return "";
}

bool isReadOnly(int item) {
  return item == DEVICE_INFO || item == PET_STATUS;
}

bool isToggle(int item) {
  return item == USB_DRIVE || item == SCROLL_DIRECTION || item == SAVER_MOTIF || item == SLEEP_DIM || item == HOST_OS;
}

String valueText(int item) {
  switch (item) {
    case BRIGHTNESS: return String(values.brightness) + " %";
    case SCREENSAVER: return SAVER_TEXTS[values.saverIndex];
    case SAVER_MOTIF: return values.saverMotif == SaverMotif::Cat ? "Haustier" : "GIFs";
    case PET: {
      const int choice = petChoice();
      if (choice == 0) return "Finn";
      return choice > 0 ? pets::name(choice - 1) : values.pet;
    }
    case PET_STATUS: return petcare::moodText();
    case PET_SWAP: return PET_SWAP_TEXTS[values.petSwapIndex];
    case BACKGROUND: {
      if (!values.background[0]) return "Aus";
      String name = values.background;
      name = name.substring(0, name.length() - 4);  // ohne ".gif"
      if (name.length() > 14) name = name.substring(0, 12) + "...";
      return name;
    }
    case SLEEP: return SLEEP_TEXTS[values.sleepIndex];
    case SLEEP_DIM: return values.sleepDim ? "Gedimmt" : "Aus";
    case LEDS: return values.ledLevel == 0 ? String("Aus") : String(values.ledLevel) + " %";
    case LED_COLOR: {
      const int choice = colorChoice();
      if (choice == 0) return "Modusfarbe";
      return choice > 0 ? PALETTE[choice - 1].name : "Eigene";
    }
    case LED_DURATION: return FLASH_TEXTS[values.flashIndex];
    case LED_AMBIENT: return AMBIENT_TEXTS[values.ambientIndex];
    case LED_IDLE: return IDLE_TEXTS[(int)values.ledIdle];
    case SCROLL_DIRECTION: return values.scrollReverse ? "Umgekehrt" : "Normal";
    case HOST_OS: return values.host == hid::Host::Mac ? "macOS" : "Windows";
    case BTN_CLICK:
    case BTN_DOUBLE:
    case BTN_LONG:
    case KEY1_CLICK:
    case KEY1_DOUBLE:
    case KEY1_LONG:
    case KEY2_CLICK:
    case KEY2_DOUBLE:
    case KEY2_LONG: return buttons::name(buttonSlot(item));
    case USB_DRIVE:
      if (applink::appConnected()) return "Gesperrt";
      return storage::driveEnabled() ? "An" : "Aus";
    case DEVICE_INFO: return String("v") + config::FIRMWARE_VERSION;
  }
  return "";
}

bool isOn(int item) {
  switch (item) {
    case SCREENSAVER: return screensaverDelayMs() != 0;
    case BACKGROUND: return values.background[0] != '\0';
    case SLEEP: return sleepDelayMs() != 0;
    case PET_SWAP: return petSwapMs() != 0;
    case LEDS: return values.ledLevel > 0;
    case LED_AMBIENT: return values.ambientIndex > 0;
    case LED_IDLE: return values.ledIdle != LedIdle::Off;
    case BTN_CLICK:
    case BTN_DOUBLE:
    case BTN_LONG:
    case KEY1_CLICK:
    case KEY1_DOUBLE:
    case KEY1_LONG:
    case KEY2_CLICK:
    case KEY2_DOUBLE:
    case KEY2_LONG: return buttonSlot(item) != buttons::NONE;
    case USB_DRIVE: return storage::driveEnabled();
  }
  return true;
}

int valuePercent(int item) {
  switch (item) {
    case BRIGHTNESS: return values.brightness;
    case SCREENSAVER: return values.saverIndex * 100 / (SAVER_COUNT - 1);
    case SLEEP: return values.sleepIndex * 100 / (SLEEP_COUNT - 1);
    case PET_SWAP: return values.petSwapIndex * 100 / (PET_SWAP_COUNT - 1);
    case LEDS: return values.ledLevel;
    case LED_COLOR: return 100;  // voller Ring in der gewaehlten Farbe
    case LED_DURATION: return values.flashIndex * 100 / (FLASH_COUNT - 1);
    case LED_AMBIENT: return values.ambientIndex * 100 / (LED_AMBIENT_COUNT - 1);
    case BTN_CLICK:
    case BTN_DOUBLE:
    case BTN_LONG:
    case KEY1_CLICK:
    case KEY1_DOUBLE:
    case KEY1_LONG:
    case KEY2_CLICK:
    case KEY2_DOUBLE:
    case KEY2_LONG: {
      const int n = buttons::optionCount();
      return max(buttons::optionIndex(buttonSlot(item)), 0) * 100 / max(n - 1, 1);
    }
  }
  return -1;
}

String detailText(int item) {
  switch (item) {
    case SAVER_MOTIF: {
      if (cat()) return "Tippen: streicheln, halten: füttern";
      if (gifs::count() == 0) return "Schoner ohne GIFs: Ringe";
      char text[40];
      snprintf(text, sizeof(text), "Schoner mit %d GIFs", gifs::count());
      return text;
    }
    case SCREENSAVER:
      if (!screensaverDelayMs()) return "kein Schoner";
      return "ohne Bedienung startet der GIF-Schoner";
    case PET_STATUS: {
      char text[48];
      const int n = petcare::treats();
      if (n >= petcare::TREAT_MAX) {
        snprintf(text, sizeof(text), "%d Leckerlis (voll)", n);
      } else {
        snprintf(text, sizeof(text), "%d Leckerli%s, nächstes in %d", n, n == 1 ? "" : "s", petcare::stepsToNextTreat());
      }
      return text;
    }
    case PET: {
      if (petChoice() < 0) return "Ordner fehlt";
      if (pets::count() == 0) return "eingebaut; weitere im Ordner pets";
      char text[40];
      snprintf(text, sizeof(text), "%d weitere auf dem Laufwerk", pets::count());
      return text;
    }
    case PET_SWAP:
      if (!petSwapMs()) return "immer dasselbe Tier";
      return "das Tier läuft hinaus, das nächste herein";
    case BACKGROUND: {
      if (backgroundChoice() < 0) return "Datei fehlt";
      if (background::count() == 0) return "Ordner backgrounds leer";
      char text[32];
      snprintf(text, sizeof(text), "%d verfügbar", background::count());
      return text;
    }
    case SLEEP:
      if (!sleepDelayMs()) return cat() ? String(petName()) + " bleibt wach, Display bleibt an" : "Display bleibt an";
      return cat() ? String("ohne Bedienung: ") + petName() + " schläft ein" : "ohne Bedienung";
    case SLEEP_DIM:
      return values.sleepDim ? "Display dunkler" : "Display aus";
    case LED_COLOR:
      return values.ledFixed ? "für alle Modi" : "je nach Modus";
    case LED_DURATION:
      return "beim Drehen und Klicken";
    case LED_AMBIENT:
      if (!values.ambientIndex) return "nur Aufleuchten beim Bedienen";
      return cat() ? String("leuchtet, solange ") + petName() + " wach ist" : "leuchtet bis Schoner oder Standby";
    case LED_IDLE:
      return cat() ? String("während ") + petName() + " schläft" : "im Schoner und im Standby";
    case SCROLL_DIRECTION:
      return values.scrollReverse ? "Rechts drehen = hoch" : "Rechts drehen = runter";
    case BTN_CLICK:
    case BTN_DOUBLE:
    case BTN_LONG:
    case KEY1_CLICK:
    case KEY1_DOUBLE:
    case KEY1_LONG:
    case KEY2_CLICK:
    case KEY2_DOUBLE:
    case KEY2_LONG: {
      String text = isKey(item) ? String("Taste ") + (keyOf(item) + 1) : String("im Modus ") + modeInfo(menuMode).name;
      if (buttonSlot(item) == buttons::MIC_MUTE) text = text + " (" + hid::micMuteText() + ")";
      return text;
    }
    case HOST_OS:
      return values.host == hid::Host::Mac ? "Mac-Kürzel, Cmd statt Strg" : "Kürzel für Windows";
    case USB_DRIVE: {
      if (applink::appConnected()) return "App verbunden";
      char text[48];
      snprintf(text, sizeof(text), "%d GIFs, %.1f MB frei", gifs::count(), storage::freeKB() / 1024.0f);
      return text;
    }
    case DEVICE_INFO: {
      char text[48];
      snprintf(text, sizeof(text), "%.1f von %.1f MB frei", storage::freeKB() / 1024.0f, storage::totalKB() / 1024.0f);
      return text;
    }
  }
  return "";
}

bool detailInList(int item) {
  return isReadOnly(item) || isToggle(item) || isButton((Item)item);
}

int32_t valueColor(int item, Mode current) {
  if (item == LED_COLOR) return ledColor(current);
  return -1;
}

void toggle(int item) {
  switch (item) {
    case USB_DRIVE:
      if (!applink::appConnected()) {  // App und Laufwerk duerfen nicht gleichzeitig schreiben
        storage::setDriveEnabled(!storage::driveEnabled());
      }
      break;
    case SCROLL_DIRECTION:
      values.scrollReverse = !values.scrollReverse;
      unsaved = true;
      save();
      break;
    case SLEEP_DIM:
      values.sleepDim = !values.sleepDim;
      unsaved = true;
      save();
      break;
    case HOST_OS:
      values.host = values.host == hid::Host::Mac ? hid::Host::Windows : hid::Host::Mac;
      hid::setHost(values.host);
      unsaved = true;
      save();
      break;
    case SAVER_MOTIF:
      values.saverMotif = values.saverMotif == SaverMotif::Cat ? SaverMotif::Gifs : SaverMotif::Cat;
      unsaved = true;
      save();
      break;
  }
}

void adjust(int item, int delta) {
  const int step = delta > 0 ? 1 : -1;
  switch (item) {
    case BRIGHTNESS:
      values.brightness = clampInt(values.brightness + delta, BRIGHTNESS_MIN, 100);
      display::setBrightness(values.brightness);
      break;
    case SCREENSAVER:
      values.saverIndex = clampInt(values.saverIndex + step, 0, SAVER_COUNT - 1);
      break;
    case SLEEP:
      values.sleepIndex = clampInt(values.sleepIndex + step, 0, SLEEP_COUNT - 1);
      break;
    case PET_SWAP:
      values.petSwapIndex = clampInt(values.petSwapIndex + step, 0, PET_SWAP_COUNT - 1);
      break;
    case LEDS:
      values.ledLevel = clampInt(values.ledLevel + delta, 0, 100);
      leds::onAction();  // Vorschau
      break;
    case LED_COLOR: {
      // 0 = Modusfarbe, 1..PALETTE_COUNT = feste Farbe; eine eigene Farbe aus der App wird beim Drehen ersetzt
      const int current = colorChoice();
      const int next = current < 0 ? (step > 0 ? 1 : 0) : clampInt(current + step, 0, PALETTE_COUNT);
      values.ledFixed = next > 0;
      if (next > 0) values.ledColor = PALETTE[next - 1].rgb;
      leds::onAction();
      break;
    }
    case LED_DURATION:
      values.flashIndex = clampInt(values.flashIndex + step, 0, FLASH_COUNT - 1);
      leds::onAction();
      break;
    case LED_AMBIENT:
      values.ambientIndex = clampInt(values.ambientIndex + step, 0, LED_AMBIENT_COUNT - 1);
      leds::refresh();
      break;
    case LED_IDLE:
      values.ledIdle = (LedIdle)clampInt((int)values.ledIdle + step, 0, LED_IDLE_COUNT - 1);
      leds::previewIdle();
      break;
    case BTN_CLICK:
    case BTN_DOUBLE:
    case BTN_LONG:
    case KEY1_CLICK:
    case KEY1_DOUBLE:
    case KEY1_LONG:
    case KEY2_CLICK:
    case KEY2_DOUBLE:
    case KEY2_LONG: {
      // Feste Aktionen, dann die Makros; ein geloeschtes Makro wird beim Drehen ersetzt
      uint8_t &slot = buttonSlot(item);
      const int current = buttons::optionIndex(slot);
      const int next = current < 0 ? 0 : clampInt(current + step, 0, buttons::optionCount() - 1);
      if (next == current) return;
      slot = buttons::optionAt(next);
      break;
    }
    case PET: {
      // 0 = Finn, 1..count = Ordner; ein fehlender Ordner wird beim Drehen ersetzt
      const int current = petChoice();
      const int next = current < 0 ? (step > 0 ? 1 : 0) : clampInt(current + step, 0, pets::count());
      if (next == current) return;
      setPet(next > 0 ? pets::folder(next - 1) : "");
      break;
    }
    case BACKGROUND: {
      // 0 = keiner, 1..count = Datei; eine fehlende Datei wird beim Drehen ersetzt
      const int current = backgroundChoice();
      const int next = current < 0 ? (step > 0 ? 1 : 0) : clampInt(current + step, 0, background::count());
      if (next == current) return;
      setBackground(next > 0 ? background::fileName(next - 1) : "");
      break;
    }
    default:
      return;
  }
  unsaved = true;
}

void save() {
  if (!unsaved) return;
  prefs.begin("makropad", false);
  prefs.putUChar("bright", values.brightness);
  prefs.putUChar("led", values.ledLevel);
  prefs.putUChar("saver", values.saverIndex);
  prefs.putUChar("savermotif", (uint8_t)values.saverMotif);
  prefs.putUChar("sleep", values.sleepIndex);
  prefs.putBool("sleepdim", values.sleepDim);
  prefs.putBool("scrollrev", values.scrollReverse);
  char key[8];
  for (int m = 0; m < MODE_COUNT; ++m) {
    snprintf(key, sizeof(key), "mcol%d", m);
    prefs.putUInt(key, values.modeColors[m]);
  }
  prefs.putBool("ledfixed", values.ledFixed);
  prefs.putUInt("ledcol", values.ledColor);
  prefs.putUInt("mutecol", values.muteColor);
  prefs.putUInt("macrocol", values.macroColor);
  prefs.putUChar("ledflash", values.flashIndex);
  prefs.putUChar("ledambient", values.ambientIndex);
  prefs.putUChar("ledidle", (uint8_t)values.ledIdle);
  prefs.putString("bg", values.background);
  prefs.putString("pet", values.pet);
  prefs.putUChar("petswap", values.petSwapIndex);
  prefs.putBytes("buttons", values.buttons, sizeof(values.buttons));
  prefs.putBytes("keys", values.keys, sizeof(values.keys));
  prefs.putUChar("hostos", values.host == hid::Host::Mac ? 1 : 0);
  prefs.end();
  unsaved = false;
}

void toJson(JsonObject out) {
  out["brightness"] = values.brightness;
  out["brightness_min"] = BRIGHTNESS_MIN;
  out["leds"] = values.ledLevel;
  out["screensaver_s"] = SAVER_DELAYS_MS[values.saverIndex] / 1000;
  addOptions(out["screensaver_options_s"].to<JsonArray>(), SAVER_DELAYS_MS, SAVER_COUNT);
  out["saver_content"] = values.saverMotif == SaverMotif::Cat ? "cat" : "gifs";
  out["sleep_s"] = SLEEP_DELAYS_MS[values.sleepIndex] / 1000;
  addOptions(out["sleep_options_s"].to<JsonArray>(), SLEEP_DELAYS_MS, SLEEP_COUNT);
  out["sleep_dim"] = values.sleepDim;
  out["scroll_reverse"] = values.scrollReverse;
  out["host_os"] = values.host == hid::Host::Mac ? "mac" : "windows";

  JsonArray modeColors = out["mode_colors"].to<JsonArray>();
  for (int m = 0; m < MODE_COUNT; ++m) modeColors.add(values.modeColors[m]);
  out["led_fixed"] = values.ledFixed;
  out["led_color"] = values.ledColor;
  out["mute_color"] = values.muteColor;
  out["macro_color"] = values.macroColor;
  JsonArray palette = out["led_palette"].to<JsonArray>();
  for (const NamedColor &c : PALETTE) palette.add(c.rgb);
  out["led_flash_ms"] = FLASH_MS[values.flashIndex];
  JsonArray flashOptions = out["led_flash_options_ms"].to<JsonArray>();
  for (uint16_t ms : FLASH_MS) flashOptions.add(ms);
  out["led_ambient"] = values.ambientIndex;
  out["led_idle"] = (int)values.ledIdle;
  out["background"] = values.background;
  background::listJson(out["background_options"].to<JsonArray>());
  out["pet"] = values.pet;
  out["pet_swap_s"] = PET_SWAP_MS[values.petSwapIndex] / 1000;
  addOptions(out["pet_swap_options_s"].to<JsonArray>(), PET_SWAP_MS, PET_SWAP_COUNT);
  petcare::toJson(out);
  pets::listJson(out["pet_options"].to<JsonArray>());
  // Knopf: je Modus {click, double, long} als Kennung ("mute", "macro:2" ...)
  JsonArray buttonsOut = out["buttons"].to<JsonArray>();
  for (int m = 0; m < MODE_COUNT; ++m) pressesToJson(buttonsOut.add<JsonObject>(), values.buttons[m]);
  // Externe Tasten: je Taste {click, double, long}, in allen Modi gleich
  JsonArray keysOut = out["keys"].to<JsonArray>();
  for (int k = 0; k < input::KEY_COUNT; ++k) pressesToJson(keysOut.add<JsonObject>(), values.keys[k]);
  buttons::actionsJson(out["button_actions"].to<JsonArray>());
}

void fromJson(JsonObjectConst in) {
  if (in["brightness"].is<int>()) {
    values.brightness = clampInt(in["brightness"].as<int>(), BRIGHTNESS_MIN, 100);
    display::setBrightness(values.brightness);
  }
  if (in["leds"].is<int>()) {
    values.ledLevel = clampInt(in["leds"].as<int>(), 0, 100);
  }
  if (in["screensaver_s"].is<uint32_t>()) {
    values.saverIndex = nearestIndex(SAVER_DELAYS_MS, SAVER_COUNT, in["screensaver_s"].as<uint32_t>());
  }
  if (in["saver_content"].is<const char *>()) {
    values.saverMotif = strcmp(in["saver_content"].as<const char *>(), "cat") == 0 ? SaverMotif::Cat : SaverMotif::Gifs;
  }
  if (in["sleep_s"].is<uint32_t>()) {
    values.sleepIndex = nearestIndex(SLEEP_DELAYS_MS, SLEEP_COUNT, in["sleep_s"].as<uint32_t>());
  }
  if (in["sleep_dim"].is<bool>()) values.sleepDim = in["sleep_dim"].as<bool>();
  if (in["host_os"].is<const char *>()) {
    values.host = strcmp(in["host_os"].as<const char *>(), "mac") == 0 ? hid::Host::Mac : hid::Host::Windows;
    hid::setHost(values.host);
  }
  if (in["scroll_reverse"].is<bool>()) {
    values.scrollReverse = in["scroll_reverse"].as<bool>();
  }
  if (in["mode_colors"].is<JsonArrayConst>()) {
    JsonArrayConst colors = in["mode_colors"].as<JsonArrayConst>();
    for (int m = 0; m < MODE_COUNT && m < (int)colors.size(); ++m) {
      if (colors[m].is<uint32_t>()) values.modeColors[m] = clampColor(colors[m].as<uint32_t>());
    }
  }
  if (in["led_fixed"].is<bool>()) values.ledFixed = in["led_fixed"].as<bool>();
  if (in["led_color"].is<uint32_t>()) values.ledColor = clampColor(in["led_color"].as<uint32_t>());
  if (in["mute_color"].is<uint32_t>()) values.muteColor = clampColor(in["mute_color"].as<uint32_t>());
  if (in["macro_color"].is<uint32_t>()) values.macroColor = clampColor(in["macro_color"].as<uint32_t>());
  if (in["led_flash_ms"].is<uint32_t>()) values.flashIndex = nearestFlash(in["led_flash_ms"].as<uint32_t>());
  if (in["led_ambient"].is<int>()) values.ambientIndex = clampInt(in["led_ambient"].as<int>(), 0, LED_AMBIENT_COUNT - 1);
  if (in["led_idle"].is<int>()) values.ledIdle = (LedIdle)clampInt(in["led_idle"].as<int>(), 0, LED_IDLE_COUNT - 1);
  if (in["background"].is<const char *>()) {
    const char *name = in["background"].as<const char *>();
    if (!name[0] || background::validName(name)) setBackground(name);
  }
  if (in["pet"].is<const char *>()) {
    const char *folder = in["pet"].as<const char *>();
    if (!folder[0] || pets::validFolder(folder)) setPet(folder);
  }
  if (in["pet_swap_s"].is<uint32_t>()) {
    values.petSwapIndex = nearestIndex(PET_SWAP_MS, PET_SWAP_COUNT, in["pet_swap_s"].as<uint32_t>());
  }
  if (in["buttons"].is<JsonArrayConst>()) {
    JsonArrayConst rows = in["buttons"].as<JsonArrayConst>();
    for (int m = 0; m < MODE_COUNT && m < (int)rows.size(); ++m) pressesFromJson(rows[m], values.buttons[m]);
  }
  if (in["keys"].is<JsonArrayConst>()) {
    JsonArrayConst rows = in["keys"].as<JsonArrayConst>();
    for (int k = 0; k < input::KEY_COUNT && k < (int)rows.size(); ++k) pressesFromJson(rows[k], values.keys[k]);
  }
  leds::refresh();
  unsaved = true;
  save();
}

}  // namespace settings
