#include "ui.h"

#include <Arduino.h>
#include <lvgl.h>

#include "config.h"
#include "out.h"
#include "display.h"
#include "font_de.h"
#include "gifs.h"
#include "macros.h"
#include "pet.h"
#include "settings.h"
#include "storage.h"

namespace {

// ---------- Farben ----------
const lv_color_t COLOR_BG = lv_color_black();
const lv_color_t COLOR_TRACK = lv_color_hex(0x262626);
const lv_color_t COLOR_DOT_OFF = lv_color_hex(0x404040);
const lv_color_t COLOR_TEXT = lv_color_hex(0xEDEDED);

// ---------- Modus ----------
Mode currentMode = Mode::Volume;
lv_obj_t *dots[MODE_COUNT];

lv_color_t modeColor() {
  return lv_color_hex(settings::modeColor(currentMode));
}

// ---------- Overlay ----------
constexpr int RING_SIZE = 232;
constexpr int MARK_LENGTH = 40;       // Laenge der Markierung in Grad
constexpr int DEGREES_PER_STEP = 10;  // so weit wandert die Markierung pro Lautstaerke-Schritt

lv_obj_t *overlay;
lv_obj_t *mark;
lv_obj_t *icon;
lv_obj_t *caption;
int markRotation = 250;

// ---------- Bildschirmschoner ----------
struct SaverRing {
  int size;
  int width;
  uint32_t color;
  int length;         // Bogenlaenge in Grad
  uint32_t periodMs;  // Dauer einer Umdrehung
  bool clockwise;
};

const SaverRing SAVER_RINGS[] = {
    {220, 10, 0x00C2D1, 120, 7000, true},
    {180, 8, 0x8E4EC6, 90, 5000, false},
    {140, 6, 0xF76B15, 60, 3500, true},
};
constexpr int SAVER_RING_COUNT = sizeof(SAVER_RINGS) / sizeof(SAVER_RINGS[0]);

lv_obj_t *saver;
lv_obj_t *ringsLayer;
lv_obj_t *saverArcs[SAVER_RING_COUNT];
lv_obj_t *gifObj = nullptr;  // nur waehrend des Bildschirmschoners vorhanden
lv_img_dsc_t gifDsc;

uint32_t lastActivity = 0;
bool saverActive = false;
bool catShown = false;  // Katze ist der Startbildschirm (bleibt beim Bedienen sichtbar)
bool sleeping = false;  // Ruhezustand: Display aus (keine Animation) oder gedimmt
bool dimmed = false;    // Ruhezustand nur gedimmt
bool settingsVisible = false;
bool macrosVisible = false;

// Bogen ohne Hintergrund und Knopf, nur der farbige Indikator
lv_obj_t *createArc(lv_obj_t *parent, int size, int width, lv_color_t color, int length) {
  lv_obj_t *arc = lv_arc_create(parent);
  lv_obj_set_size(arc, size, size);
  lv_obj_center(arc);
  lv_obj_remove_style(arc, nullptr, LV_PART_KNOB);
  lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(arc, color, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
  lv_arc_set_bg_angles(arc, 0, 360);
  lv_arc_set_angles(arc, 0, length);
  return arc;
}

// Vollflaechiger, transparenter Container ohne Rahmen/Abstand
lv_obj_t *createLayer(lv_obj_t *parent) {
  lv_obj_t *layer = lv_obj_create(parent);
  lv_obj_remove_style_all(layer);
  lv_obj_set_size(layer, LV_PCT(100), LV_PCT(100));
  lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  return layer;
}

void buildOverlay(lv_obj_t *screen) {
  overlay = createLayer(screen);

  // Grauer Ring als Spur, darauf die bewegliche Markierung
  createArc(overlay, RING_SIZE, 6, COLOR_TRACK, 360);
  mark = createArc(overlay, RING_SIZE, 10, modeColor(), MARK_LENGTH);
  lv_arc_set_rotation(mark, markRotation);

  icon = lv_label_create(overlay);
  lv_obj_set_style_text_font(icon, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(icon, COLOR_TEXT, 0);
  lv_obj_align(icon, LV_ALIGN_CENTER, 0, -14);

  caption = lv_label_create(overlay);
  lv_obj_set_style_text_font(caption, &font_de_20, 0);
  lv_obj_set_style_text_color(caption, COLOR_TEXT, 0);
  lv_obj_align(caption, LV_ALIGN_CENTER, 0, 40);

  // Punkte unten: zeigen, welcher Modus aktiv ist
  constexpr int DOT_SIZE = 8;
  constexpr int DOT_GAP = 16;
  for (int i = 0; i < MODE_COUNT; ++i) {
    lv_obj_t *dot = lv_obj_create(overlay);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, DOT_SIZE, DOT_SIZE);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_align(dot, LV_ALIGN_CENTER, i * DOT_GAP - (MODE_COUNT - 1) * DOT_GAP / 2, 78);
    dots[i] = dot;
  }
}

void updateDots() {
  for (int i = 0; i < MODE_COUNT; ++i) {
    const bool active = i == static_cast<int>(currentMode);
    lv_obj_set_style_bg_color(dots[i], active ? modeColor() : COLOR_DOT_OFF, 0);
  }
}

void buildSaver(lv_obj_t *screen) {
  saver = createLayer(screen);
  ringsLayer = createLayer(saver);
  for (int i = 0; i < SAVER_RING_COUNT; ++i) {
    const SaverRing &r = SAVER_RINGS[i];
    saverArcs[i] = createArc(ringsLayer, r.size, r.width, lv_color_hex(r.color), r.length);
  }
  lv_obj_add_flag(saver, LV_OBJ_FLAG_HIDDEN);
}

void rotateArc(void *arc, int32_t angle) {
  lv_arc_set_rotation(static_cast<lv_obj_t *>(arc), angle);
}

// Naechstes GIF laden und abspielen; false -> keine (gueltigen) GIFs, Ringe verwenden
bool startGif() {
  const uint8_t *data;
  size_t size;
  const char *name;
  if (storage::busy()) return false;  // PC schreibt gerade: Dateien evtl. unvollstaendig
  for (int attempt = 0; attempt < gifs::count(); ++attempt) {
    if (!gifs::loadNext(data, size, name)) return false;

    gifDsc = {};
    gifDsc.header.cf = LV_IMG_CF_RAW;
    gifDsc.data = data;
    gifDsc.data_size = size;

    gifObj = lv_gif_create(saver);
    lv_gif_set_src(gifObj, &gifDsc);
    if (reinterpret_cast<lv_gif_t *>(gifObj)->gif != nullptr) {
      lv_obj_center(gifObj);
      out::printf("GIF: %s (%u KB)\n", name, (unsigned)(size / 1024));
      return true;
    }
    out::printf("GIF: %s ist ungueltig, uebersprungen\n", name);
    lv_obj_del(gifObj);
    gifObj = nullptr;
  }
  return false;
}

bool catWanted() {
  return settings::get().saverMotif == settings::SaverMotif::Cat && pet::available();
}

// Startbildschirm: die Katze (immer an) oder das Overlay mit grossem Symbol
void showHome() {
  if (catWanted()) {
    lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
    if (!catShown) {
      catShown = true;
      pet::show();
    }
  } else {
    if (catShown) {
      catShown = false;
      pet::hide();
    }
    lv_obj_clear_flag(overlay, LV_OBJ_FLAG_HIDDEN);
  }
}

// Startbildschirm verdecken (Einstellungs-/Makro-Seite, Bildschirmschoner)
void hideHome() {
  lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
  if (catShown) {
    catShown = false;
    pet::hide();
  }
}

// Bildschirmschoner mit GIFs bzw. Ringen (nicht bei der Katze, die ist immer an)
void startSaver() {
  saverActive = true;
  hideHome();
  lv_obj_clear_flag(saver, LV_OBJ_FLAG_HIDDEN);

  if (startGif()) {
    lv_obj_add_flag(ringsLayer, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  lv_obj_clear_flag(ringsLayer, LV_OBJ_FLAG_HIDDEN);
  for (int i = 0; i < SAVER_RING_COUNT; ++i) {
    const SaverRing &r = SAVER_RINGS[i];
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, saverArcs[i]);
    lv_anim_set_exec_cb(&a, rotateArc);
    lv_anim_set_values(&a, r.clockwise ? 0 : 360, r.clockwise ? 360 : 0);
    lv_anim_set_time(&a, r.periodMs);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_linear);
    lv_anim_start(&a);
  }
}

// Bildschirmschoner beenden; der Aufrufer entscheidet, was danach sichtbar ist
void stopSaver() {
  saverActive = false;
  if (gifObj) {
    lv_obj_del(gifObj);  // gibt Decoder-Speicher und Timer frei
    gifObj = nullptr;
  }
  for (int i = 0; i < SAVER_RING_COUNT; ++i) {
    lv_anim_del(saverArcs[i], rotateArc);
  }
  lv_obj_add_flag(saver, LV_OBJ_FLAG_HIDDEN);
}

// Ruhezustand: Display aus (Animation gestoppt) oder nur gedimmt (alles laeuft weiter)
void enterSleep() {
  sleeping = true;
  dimmed = settings::get().sleepDim;
  if (dimmed) {
    display::setBrightness(settings::dimBrightness());
    return;
  }
  if (saverActive) stopSaver();
  display::setBrightness(0);
}

void leaveSleep() {
  if (!sleeping) return;
  sleeping = false;
  dimmed = false;
  display::setBrightness(settings::get().brightness);
}

// Overlay bzw. Katzen-Info anzeigen und Inaktivitaets-Timer neu starten.
// Mit der Katze erscheint nur eine kleine Info oben, sie selbst bleibt sichtbar.
void show(const char *symbol, const char *text, lv_color_t markColor) {
  lastActivity = millis();
  leaveSleep();
  if (saverActive) stopSaver();
  if (!settingsVisible && !macrosVisible) showHome();
  lv_label_set_text(icon, symbol);
  lv_label_set_text(caption, text);
  lv_obj_set_style_arc_color(mark, markColor, LV_PART_INDICATOR);
  pet::setDots(static_cast<int>(currentMode), modeColor());
  if (catShown) {
    pet::poke();
    pet::info(symbol, text, markColor);
  }
}

// ---------- Einstellungsseite ----------
// Eine Einstellung pro Seite. Drehen/Wischen wechselt die Einstellung,
// Klick/Tippen schaltet um bzw. startet und beendet das Bearbeiten (dann aendert Drehen den Wert).
const lv_color_t COLOR_ON = lv_color_hex(0x2EBD59);
const lv_color_t COLOR_HINT = lv_color_hex(0x8A8A8A);
constexpr uint32_t SETTINGS_REFRESH_MS = 500;
constexpr int GAUGE_ROTATION = 135;  // Ring fuer Zahlenwerte: 270 Grad, unten offen
constexpr int GAUGE_SWEEP = 270;
constexpr int MAX_SETTING_DOTS = 12;

lv_obj_t *settingsPage;
lv_obj_t *setSymbol;
lv_obj_t *setName;
lv_obj_t *setValue;
lv_obj_t *setDetail;
lv_obj_t *setHint;
lv_obj_t *setTrack;
lv_obj_t *setGauge;
lv_obj_t *setDots[MAX_SETTING_DOTS];
int selected = 0;
bool editing = false;
uint32_t lastSettingsRefresh = 0;

lv_obj_t *createText(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, int y) {
  lv_obj_t *label = lv_label_create(parent);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_style_text_color(label, color, 0);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(label, LV_ALIGN_CENTER, 0, y);
  return label;
}

void buildSettings(lv_obj_t *screen) {
  settingsPage = createLayer(screen);
  lv_obj_set_style_bg_color(settingsPage, COLOR_BG, 0);
  lv_obj_set_style_bg_opa(settingsPage, LV_OPA_COVER, 0);

  setTrack = createArc(settingsPage, RING_SIZE, 6, COLOR_TRACK, GAUGE_SWEEP);
  lv_arc_set_rotation(setTrack, GAUGE_ROTATION);
  setGauge = createArc(settingsPage, RING_SIZE, 10, COLOR_HINT, 0);
  lv_arc_set_rotation(setGauge, GAUGE_ROTATION);

  lv_label_set_text(createText(settingsPage, &font_de_14, COLOR_HINT, -84), "Einstellungen");
  setSymbol = createText(settingsPage, &font_de_20, COLOR_TEXT, -56);
  setName = createText(settingsPage, &font_de_20, COLOR_TEXT, -30);
  setValue = createText(settingsPage, &font_de_28, COLOR_TEXT, 6);
  setDetail = createText(settingsPage, &font_de_14, COLOR_TEXT, 38);
  setHint = createText(settingsPage, &font_de_14, COLOR_HINT, 88);

  constexpr int DOT_SIZE = 6;
  constexpr int DOT_GAP = 12;
  const int n = min(settings::count(), MAX_SETTING_DOTS);
  for (int i = 0; i < n; ++i) {
    lv_obj_t *dot = lv_obj_create(settingsPage);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, DOT_SIZE, DOT_SIZE);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_align(dot, LV_ALIGN_CENTER, i * DOT_GAP - (n - 1) * DOT_GAP / 2, 64);
    setDots[i] = dot;
  }

  lv_obj_add_flag(settingsPage, LV_OBJ_FLAG_HIDDEN);
}

void setHidden(lv_obj_t *obj, bool hidden) {
  if (hidden) {
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  }
}

void refreshSettings() {
  lastSettingsRefresh = millis();
  const int i = selected;
  const bool toggle = settings::isToggle(i);

  lv_label_set_text(setSymbol, settings::symbol(i));
  lv_label_set_text(setName, settings::name(i));
  lv_label_set_text(setValue, settings::valueText(i).c_str());

  // Eigene Farbe (z. B. LED-Farbe) fuer Wert und Ring, sonst gruen beim Bearbeiten bzw. grau wenn aus
  const int32_t ownColor = settings::valueColor(i, currentMode);
  lv_color_t valueColor = COLOR_TEXT;
  if (ownColor >= 0) {
    valueColor = lv_color_hex(ownColor);
  } else if (editing) {
    valueColor = COLOR_ON;
  } else if (!settings::isOn(i)) {
    valueColor = COLOR_HINT;
  } else if (toggle) {
    valueColor = COLOR_ON;
  }
  lv_obj_set_style_text_color(setValue, valueColor, 0);

  const String detail = settings::detailText(i);
  lv_label_set_text(setDetail, detail.c_str());
  setHidden(setDetail, detail.length() == 0);

  const int percent = settings::valuePercent(i);
  setHidden(setTrack, percent < 0);
  setHidden(setGauge, percent < 0);
  if (percent >= 0) {
    lv_arc_set_angles(setGauge, 0, percent * GAUGE_SWEEP / 100);
    const lv_color_t gaugeColor = ownColor >= 0 ? lv_color_hex(ownColor) : (editing ? COLOR_ON : COLOR_HINT);
    lv_obj_set_style_arc_color(setGauge, gaugeColor, LV_PART_INDICATOR);
  }

  for (int d = 0; d < min(settings::count(), MAX_SETTING_DOTS); ++d) {
    lv_obj_set_style_bg_color(setDots[d], d == i ? COLOR_TEXT : COLOR_DOT_OFF, 0);
  }

  lv_label_set_text(setHint, editing ? "Drehen, Klick: OK" : (toggle ? "Klick: Umschalten" : "Klick: Ändern"));
}

void endEditing() {
  if (editing) {
    editing = false;
    settings::save();
  }
}

// ---------- Makro-Seite ----------
// Runde Tasten im Kreis, in der Mitte der Name des ausgewaehlten Makros.
// Drehen waehlt, Klick fuehrt aus; Tippen auf eine Taste waehlt und fuehrt sofort aus.
constexpr int MAX_MACROS = config::MACRO_MAX;
constexpr int MACRO_BUTTON_SIZE = 46;
constexpr int MACRO_RING_RADIUS = 84;  // Abstand der Tastenmitten vom Bildschirmmittelpunkt
constexpr uint32_t MACRO_FEEDBACK_MS = 1200;
const lv_color_t COLOR_BUTTON = lv_color_hex(0x262626);

lv_obj_t *macroPage;
lv_obj_t *macroButtons[MAX_MACROS];
lv_point_t macroPos[MAX_MACROS];  // Tastenmitte relativ zur Bildschirmmitte
lv_obj_t *macroName;
lv_obj_t *macroHint;
int macroCount = 0;
int macroSelected = 0;
uint32_t macroFeedbackAt = 0;  // 0 = keine Rueckmeldung sichtbar

// Tasten und Texte (neu) anlegen, z. B. nachdem die App die Makros geaendert hat
void populateMacros() {
  lv_obj_clean(macroPage);
  macroCount = min(macros::count(), MAX_MACROS);
  if (macroSelected >= macroCount) macroSelected = 0;
  for (int i = 0; i < macroCount; ++i) {
    // gleichmaessig im Kreis, beginnend oben, im Uhrzeigersinn
    const float angle = -PI / 2 + 2 * PI * i / macroCount;
    lv_obj_t *btn = lv_obj_create(macroPage);
    lv_obj_remove_style_all(btn);
    lv_obj_set_size(btn, MACRO_BUTTON_SIZE, MACRO_BUTTON_SIZE);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    macroPos[i].x = lroundf(MACRO_RING_RADIUS * cosf(angle));
    macroPos[i].y = lroundf(MACRO_RING_RADIUS * sinf(angle));
    lv_obj_align(btn, LV_ALIGN_CENTER, macroPos[i].x, macroPos[i].y);

    lv_obj_t *sym = lv_label_create(btn);
    lv_obj_set_style_text_font(sym, &font_de_20, 0);
    lv_obj_set_style_text_color(sym, COLOR_TEXT, 0);
    lv_label_set_text(sym, macros::get(i).symbol);
    lv_obj_center(sym);
    macroButtons[i] = btn;
  }

  macroName = createText(macroPage, &font_de_14, COLOR_TEXT, -8);
  lv_label_set_long_mode(macroName, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(macroName, 110);
  lv_obj_align(macroName, LV_ALIGN_CENTER, 0, -8);
  macroHint = createText(macroPage, &font_de_14, COLOR_HINT, 20);
}

void buildMacros(lv_obj_t *screen) {
  macroPage = createLayer(screen);
  lv_obj_set_style_bg_color(macroPage, COLOR_BG, 0);
  lv_obj_set_style_bg_opa(macroPage, LV_OPA_COVER, 0);
  populateMacros();
  lv_obj_add_flag(macroPage, LV_OBJ_FLAG_HIDDEN);
}

void refreshMacros() {
  const lv_color_t accent = lv_color_hex(settings::get().macroColor);
  const bool feedback = macroFeedbackAt != 0;
  for (int i = 0; i < macroCount; ++i) {
    const bool sel = i == macroSelected;
    lv_obj_set_style_bg_color(macroButtons[i], sel && feedback ? accent : COLOR_BUTTON, 0);
    lv_obj_set_style_border_width(macroButtons[i], sel ? 3 : 0, 0);
    lv_obj_set_style_border_color(macroButtons[i], accent, 0);
  }
  lv_label_set_text(macroName, macros::get(macroSelected).name.c_str());
  lv_label_set_text(macroHint, feedback ? LV_SYMBOL_OK " Ausgeführt" : "Klick: Ausführen");
  lv_obj_set_style_text_color(macroHint, feedback ? accent : COLOR_HINT, 0);
}

}  // namespace

namespace ui {

void begin() {
  lv_obj_t *screen = lv_scr_act();
  lv_obj_set_style_bg_color(screen, COLOR_BG, 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
  lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

  buildOverlay(screen);
  buildSaver(screen);
  if (!pet::begin(screen)) out::printf("Haustier: kein Speicher fuer das Bild\n");
  buildSettings(screen);
  buildMacros(screen);
  setMode(Mode::Volume);
}

void update() {
  lv_timer_handler();
  const uint32_t now = millis();

  if (macrosVisible) {
    if (macroFeedbackAt != 0 && now - macroFeedbackAt >= MACRO_FEEDBACK_MS) {
      macroFeedbackAt = 0;
      refreshMacros();
    }
    if (now - lastActivity >= config::MACRO_TIMEOUT_MS) {
      closeMacros();
    }
    return;  // kein Bildschirmschoner, solange die Makro-Seite offen ist
  }

  if (settingsVisible) {
    if (now - lastSettingsRefresh >= SETTINGS_REFRESH_MS) {
      refreshSettings();  // z. B. USB-Laufwerk hat sich selbst geschlossen
    }
    if (now - lastActivity >= config::SETTINGS_TIMEOUT_MS) {
      closeSettings();
    }
    return;  // kein Bildschirmschoner, solange die Einstellungen offen sind
  }

  // Schoner-Motiv geaendert (Menue oder App): Startbildschirm anpassen
  if (!saverActive && catWanted() != catShown) showHome();
  // Katze laeuft weiter, ausser das Display ist ganz aus
  if (catShown && !(sleeping && !dimmed)) pet::update();
  if (sleeping) return;

  const uint32_t idle = now - lastActivity;
  const uint32_t sleepDelay = settings::sleepDelayMs();
  if (sleepDelay != 0 && idle >= sleepDelay) {
    enterSleep();
    return;
  }

  // Bildschirmschoner nur mit GIFs/Ringen; die Katze ist dauerhaft da
  const uint32_t saverDelay = settings::screensaverDelayMs();
  if (!catShown && !saverActive && saverDelay != 0 && idle >= saverDelay) {
    startSaver();
  }
}

bool isSleeping() {
  return sleeping;
}

bool settingsOpen() {
  return settingsVisible;
}

void openSettings() {
  leaveSleep();
  if (saverActive) {
    stopSaver();
  }
  settingsVisible = true;
  editing = false;
  lastActivity = millis();
  refreshSettings();
  hideHome();
  lv_obj_clear_flag(settingsPage, LV_OBJ_FLAG_HIDDEN);
}

void closeSettings() {
  endEditing();
  settingsVisible = false;
  lv_obj_add_flag(settingsPage, LV_OBJ_FLAG_HIDDEN);
  wake();  // zeigt den Startbildschirm
}

void keepAlive() {
  lastActivity = millis();
}

void settingsRotate(int delta, int accel) {
  lastActivity = millis();
  if (editing) {
    settings::adjust(selected, settings::isContinuous(selected) ? delta * accel : delta);
  } else {
    const int n = settings::count();
    selected = ((selected + delta) % n + n) % n;
  }
  refreshSettings();
}

void settingsClick() {
  lastActivity = millis();
  if (settings::isToggle(selected)) {
    settings::toggle(selected);
  } else if (editing) {
    endEditing();
  } else {
    editing = true;
  }
  refreshSettings();
}

void settingsSwipe(int direction) {
  endEditing();
  settingsRotate(direction, 1);
}

bool macrosOpen() {
  return macrosVisible;
}

void openMacros() {
  leaveSleep();
  if (saverActive) {
    stopSaver();
  }
  macrosVisible = true;
  macroFeedbackAt = 0;
  lastActivity = millis();
  refreshMacros();
  hideHome();
  lv_obj_clear_flag(macroPage, LV_OBJ_FLAG_HIDDEN);
}

void closeMacros() {
  macrosVisible = false;
  lv_obj_add_flag(macroPage, LV_OBJ_FLAG_HIDDEN);
  wake();  // zeigt den Startbildschirm
}

void macrosRotate(int delta) {
  lastActivity = millis();
  macroSelected = ((macroSelected + delta) % macroCount + macroCount) % macroCount;
  macroFeedbackAt = 0;
  refreshMacros();
}

void reloadMacros() {
  macroFeedbackAt = 0;
  populateMacros();
  refreshMacros();
}

int macrosSelected() {
  return macroSelected;
}

int macrosHitTest(int x, int y) {
  lastActivity = millis();
  const int r = MACRO_BUTTON_SIZE / 2 + 6;  // etwas Toleranz um die Taste
  for (int i = 0; i < macroCount; ++i) {
    const int dx = x - (LV_HOR_RES / 2 + macroPos[i].x);
    const int dy = y - (LV_VER_RES / 2 + macroPos[i].y);
    if (dx * dx + dy * dy <= r * r) {
      macroSelected = i;
      return i;
    }
  }
  return -1;
}

void macroExecuted(int index) {
  lastActivity = millis();
  macroSelected = index;
  macroFeedbackAt = millis();
  if (macroFeedbackAt == 0) macroFeedbackAt = 1;
  refreshMacros();
}

bool screensaverActive() {
  if (saverActive || sleeping) return true;
  // Mit der Katze gibt es keinen Schoner; nach der Schoner-Zeit gilt sie als "ruhend" (LED-Effekt)
  const uint32_t saverDelay = settings::screensaverDelayMs();
  return catShown && saverDelay != 0 && millis() - lastActivity >= saverDelay;
}

bool catVisible() {
  return catShown && !(sleeping && !dimmed);
}

void petCat() {
  lastActivity = millis();
  leaveSleep();
  pet::stroke();
}

void reloadScreensaver() {
  if (saverActive) {
    stopSaver();
    startSaver();
  }
}

void setMode(Mode mode) {
  currentMode = mode;
  updateDots();
  const ModeInfo &info = modeInfo(mode);
  show(info.symbol, info.name, modeColor());
  if (catShown) pet::react(pet::Reaction::Jump);
}

void wake() {
  const ModeInfo &info = modeInfo(currentMode);
  show(info.symbol, info.name, modeColor());
}

void onRotate(int steps, const char *symbol, const char *text) {
  show(symbol, text, modeColor());
  markRotation = ((markRotation + steps * DEGREES_PER_STEP) % 360 + 360) % 360;
  lv_arc_set_rotation(mark, markRotation);
  if (!catShown) return;
  switch (currentMode) {
    case Mode::Volume:
      pet::react(steps > 0 ? pet::Reaction::Happy : pet::Reaction::Annoyed);
      break;
    case Mode::Scroll: {
      const int down = settings::get().scrollReverse ? -steps : steps;
      pet::react(down > 0 ? pet::Reaction::LookDown : pet::Reaction::LookUp);
      break;
    }
    case Mode::Zoom:
      pet::react(pet::Reaction::Zoom);
      break;
  }
  pet::turn(steps);
}

void onAction(const char *symbol, const char *text) {
  show(symbol, text, modeColor());
  if (catShown) pet::react(pet::Reaction::Jump);
}

void onMute() {
  show(LV_SYMBOL_MUTE, "Stumm", lv_color_hex(settings::get().muteColor));
  if (catShown) pet::react(pet::Reaction::Mute);
}

void onTransfer(int percent) {
  static int shown = -1;
  static uint32_t shownAt = 0;
  // Text nur bei Aenderung neu setzen; sonst nur den Inaktivitaets-Timer zuruecksetzen
  if (percent == shown && !saverActive && !sleeping && millis() - shownAt < 1000) {
    lastActivity = millis();
    return;
  }
  shown = percent;
  shownAt = millis();
  char text[24];
  snprintf(text, sizeof(text), "Übertrage %d %%", percent);
  show(LV_SYMBOL_UPLOAD, text, lv_color_hex(config::MACRO_COLOR));
}

}  // namespace ui
