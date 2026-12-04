#include "ui.h"

#include <Arduino.h>
#include <lvgl.h>

#include "config.h"
#include "gifs.h"

namespace {

// ---------- Farben ----------
const lv_color_t COLOR_BG = lv_color_black();
const lv_color_t COLOR_TRACK = lv_color_hex(0x262626);
const lv_color_t COLOR_DOT_OFF = lv_color_hex(0x404040);
const lv_color_t COLOR_MUTE = lv_color_hex(0xE5484D);
const lv_color_t COLOR_TEXT = lv_color_hex(0xEDEDED);

// ---------- Modus ----------
Mode currentMode = Mode::Volume;
lv_obj_t *dots[MODE_COUNT];

lv_color_t modeColor() {
  return lv_color_hex(modeInfo(currentMode).color);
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
  lv_obj_set_style_text_font(caption, &lv_font_montserrat_20, 0);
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
      Serial.printf("GIF: %s (%u KB)\n", name, (unsigned)(size / 1024));
      return true;
    }
    Serial.printf("GIF: %s ist ungueltig, uebersprungen\n", name);
    lv_obj_del(gifObj);
    gifObj = nullptr;
  }
  return false;
}

void startSaver() {
  saverActive = true;
  lv_obj_add_flag(overlay, LV_OBJ_FLAG_HIDDEN);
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
  lv_obj_clear_flag(overlay, LV_OBJ_FLAG_HIDDEN);
}

// Overlay anzeigen und Inaktivitaets-Timer neu starten
void show(const char *symbol, const char *text, lv_color_t markColor) {
  lastActivity = millis();
  if (saverActive) {
    stopSaver();
  }
  lv_label_set_text(icon, symbol);
  lv_label_set_text(caption, text);
  lv_obj_set_style_arc_color(mark, markColor, LV_PART_INDICATOR);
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
  setMode(Mode::Volume);
}

void update() {
  lv_timer_handler();
  if (!saverActive && millis() - lastActivity >= config::SCREENSAVER_DELAY_MS) {
    startSaver();
  }
}

bool screensaverActive() {
  return saverActive;
}

void setMode(Mode mode) {
  currentMode = mode;
  updateDots();
  const ModeInfo &info = modeInfo(mode);
  show(info.symbol, info.name, modeColor());
}

void wake() {
  const ModeInfo &info = modeInfo(currentMode);
  show(info.symbol, info.name, modeColor());
}

void onRotate(int steps, const char *symbol, const char *text) {
  show(symbol, text, modeColor());
  markRotation = ((markRotation + steps * DEGREES_PER_STEP) % 360 + 360) % 360;
  lv_arc_set_rotation(mark, markRotation);
}

void onAction(const char *symbol, const char *text) {
  show(symbol, text, modeColor());
}

void onMute() {
  show(LV_SYMBOL_MUTE, "Stumm", COLOR_MUTE);
}

}  // namespace ui
