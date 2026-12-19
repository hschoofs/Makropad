#include "pet.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

#include "background.h"
#include "cat_sprites.h"  // Herzen, Sterne, "Z"
#include "font_de.h"
#include "mode.h"
#include "pets.h"
#include "petcare.h"
#include "settings.h"

namespace {

// ---------- Bild ----------
// Hintergrund (80x80), das Tier (64x64, Paletten-Indizes, siehe pets.h) und die Effekte werden in einer kleinen Leinwand
// zusammengesetzt und dann 3-fach vergroessert in ein RGB565-Bild kopiert, das LVGL anzeigt (ganzes Display).
constexpr int SCALE = 3;
constexpr int CANVAS = background::SIZE;    // 80 logische Pixel
constexpr int IMG_SIZE = CANVAS * SCALE;     // 240 px
constexpr lv_opa_t SLEEP_DARKEN = 110;       // schlaeft Finn, wird der Hintergrund dunkler
// Schatten unter dem Tier (nur mit Hintergrund): flache Ellipse unter den Pfoten (Mitte/Breite aus pets)
constexpr int SHADOW_RY = 4;

constexpr uint32_t TICK_MS = 30;             // so oft wird geprueft, ob sich das Bild aendert
constexpr uint32_t INFO_VISIBLE_MS = 1500;
constexpr uint32_t INFO_FADE_MS = 300;
constexpr uint32_t BLINK_MS = 150;
constexpr uint32_t SLEEP_FRAME_MS = 280;     // ruhiges Atmen im Schlaf

// Schwindelig: so viele Richtungswechsel innerhalb des Zeitfensters
constexpr int DIZZY_REVERSALS = 5;
constexpr uint32_t DIZZY_WINDOW_MS = 3000;

lv_obj_t *layer = nullptr;
lv_obj_t *img;
lv_obj_t *infoLabel;
lv_obj_t *dots[MODE_COUNT];
lv_img_dsc_t dsc;
uint16_t *pixels = nullptr;  // IMG_SIZE x IMG_SIZE, RGB565 wie von LVGL erwartet
uint16_t petColors[256];
uint16_t effectColors[CAT_PALETTE_SIZE];
uint16_t canvas[CANVAS][CANVAS];

// Ein Bild ist eine Liste von Ebenen: ein Bild des Tiers und ggf. Effekte darueber
constexpr uint16_t EFFECT = 0x8000;  // Kennung fuer Effekt-Teile (sonst Bild-Index, pets::frame())
struct Op {
  uint16_t id;
  int8_t x, y;
};
constexpr int MAX_OPS = 8;
Op ops[MAX_OPS];
int opCount = 0;
Op drawn[MAX_OPS];
int drawnCount = -1;  // -1 = neu zeichnen erzwingen
bool drawnDark = false;
uint32_t lookRevision = 0;  // Stand von background::revision(), fuer den die Farben berechnet sind
uint32_t petRevision = 0;   // Stand von pets::revision()
// Finns Position in der Leinwand (vom Hintergrund vorgegeben)
int finnX = background::FINN_DEFAULT;
int finnY = background::FINN_DEFAULT;

// ---------- Ablaeufe ----------
enum class Act : uint8_t {
  None, Happy, Annoyed, LookUp, LookDown, Zoom, Mute, Jump, Petted, Dizzy, Yawn, LookAround, FallAsleep, WakeUp,
  Eat, Trick, Play, Bored, Groom,
  Count
};

// Ein Ablauf: welche Animation des Tiers, in welcher Reihenfolge, in welchem Takt.
// Ohne 'steps' laufen alle Bilder der Animation durch (je nach Tier verschieden viele);
// 'repeat' > 1 wiederholt sie ohne Bild 0, 'reverse' spielt sie rueckwaerts.
struct Seq {
  pets::Anim anim;
  const int8_t *steps;  // feste Bildfolge (Positionen in der Animation) oder nullptr
  uint8_t stepCount;
  uint8_t repeat;
  bool reverse;
  uint16_t stepMs;      // Takt, falls das Tier keinen eigenen hat
  uint8_t hold;         // > 0: vorwaerts, letztes Bild so viele Schritte halten, rueckwaerts zurueck
};

// "look": Bilder 1-3 hoch, 5-7 runter (siehe PLAN.md, Bild-Regeln)
const int8_t LOOK_UP[] = {0, 1, 2, 2, 2, 2, 1, 0};
const int8_t LOOK_DOWN[] = {0, 5, 6, 6, 6, 6, 5, 0};

const Seq SEQS[] = {
    {pets::IDLE, nullptr, 0, 1, false, 0},        // None
    {pets::HAPPY, nullptr, 0, 1, false, 100},     // Happy
    {pets::ANNOYED, nullptr, 0, 1, false, 100},   // Annoyed
    {pets::LOOK, LOOK_UP, 8, 1, false, 120},      // LookUp
    {pets::LOOK, LOOK_DOWN, 8, 1, false, 120},    // LookDown
    {pets::ZOOM, nullptr, 0, 1, false, 100},      // Zoom
    {pets::MUTE, nullptr, 0, 1, false, 110},      // Mute
    {pets::HOP, nullptr, 0, 1, false, 80},        // Jump
    {pets::PETTED, nullptr, 0, 1, false, 150},    // Petted
    {pets::DIZZY, nullptr, 0, 3, false, 80},      // Dizzy
    {pets::YAWN, nullptr, 0, 1, false, 150},      // Yawn
    {pets::LOOK, nullptr, 0, 1, false, 160},      // LookAround
    {pets::LIE_DOWN, nullptr, 0, 1, false, 170},  // FallAsleep
    {pets::LIE_DOWN, nullptr, 0, 1, true, 70},    // WakeUp
    {pets::EAT, nullptr, 0, 2, false, 120},       // Eat (Ersatz: freut sich)
    {pets::TRICK, nullptr, 0, 2, false, 80},      // Trick (Ersatz: springt)
    {pets::PLAY, nullptr, 0, 2, false, 110},      // Play (Ersatz: freut sich, Wollknaeuel rollt)
    {pets::BORED, nullptr, 0, 1, false, 170, 35}, // Bored (Ersatz: legt sich hin, liegt 6 s, steht auf)
    {pets::GROOM, nullptr, 0, 2, false, 120},     // Groom (nur mit eigener Animation)
};
static_assert(sizeof(SEQS) / sizeof(SEQS[0]) == (int)Act::Count, "SEQS passt nicht zu Act");

Act act = Act::None;
uint32_t actStart = 0;
bool again = false;       // gleiche Reaktion kam waehrenddessen erneut -> noch einmal abspielen
Act queued = Act::None;   // nach dem Aufwachen abspielen
bool asleep = false;
uint32_t sleepStart = 0;
uint32_t lastInteraction = 0;
uint32_t lastTick = 0;
uint32_t nextBlink = 0;
uint32_t blinkEnd = 0;
uint32_t nextIdleAction = 0;  // zufaelliges Gaehnen oder Umschauen
int lastTurnDir = 0;
uint32_t reversalTimes[DIZZY_REVERSALS] = {};
int reversalIndex = 0;

uint16_t seqStepMs(Act a) {
  const pets::Clip &c = pets::clip(SEQS[(int)a].anim);
  return c.stepMs ? c.stepMs : SEQS[(int)a].stepMs;
}

int seqLength(Act a) {
  const Seq &s = SEQS[(int)a];
  if (s.steps) return s.stepCount;
  const int n = pets::clip(s.anim).count;
  if (s.hold) return 2 * n + s.hold;
  return n + (s.repeat - 1) * max(n - 1, 0);
}

// Bild (Index fuer pets::frame()) fuer Schritt 'step' des Ablaufs
uint16_t seqFrame(Act a, int step) {
  const Seq &s = SEQS[(int)a];
  const pets::Clip &c = pets::clip(s.anim);
  const int n = c.count;
  int i;
  if (s.steps) {
    i = min<int>(s.steps[step], n - 1);
  } else if (s.hold) {
    i = step < n ? step : (step < n + s.hold ? n - 1 : n - 1 - (step - n - s.hold));
  } else {
    i = step < n ? step : 1 + (step - n) % max(n - 1, 1);
    if (s.reverse) i = n - 1 - i;
  }
  return c.frames[constrain(i, 0, n - 1)];
}

uint32_t seqDuration(Act a) {
  return (uint32_t)seqLength(a) * seqStepMs(a);
}

// Naechste Aktion von selbst: froehlich oefter, gelangweilt seltener
void scheduleIdle(uint32_t now) {
  switch (petcare::level()) {
    case petcare::Mood::Happy: nextIdleAction = now + random(15000, 30000); break;
    case petcare::Mood::Bored: nextIdleAction = now + random(25000, 50000); break;
    default: nextIdleAction = now + random(20000, 45000); break;
  }
}

// Was das Tier von selbst tut, haengt von der Laune ab (Gewichte je Aktion).
// Putzen nur mit eigener Animation (der Ersatz waere die Grundhaltung, also unsichtbar).
Act chooseIdle() {
  struct Choice {
    Act act;
    uint8_t weight;
  };
  const uint8_t groom = pets::has(pets::GROOM) ? 2 : 0;
  Choice happy[] = {{Act::Trick, 3}, {Act::Play, 3}, {Act::LookAround, 2}, {Act::Yawn, 1}, {Act::Groom, groom}};
  Choice content[] = {{Act::LookAround, 3}, {Act::Yawn, 2}, {Act::Play, 1}, {Act::Groom, groom}};
  Choice bored[] = {{Act::Bored, 4}, {Act::Yawn, 3}, {Act::LookAround, 1}};
  Choice *list = content;
  int n = sizeof(content) / sizeof(content[0]);
  if (petcare::level() == petcare::Mood::Happy) {
    list = happy;
    n = sizeof(happy) / sizeof(happy[0]);
  } else if (petcare::level() == petcare::Mood::Bored) {
    list = bored;
    n = sizeof(bored) / sizeof(bored[0]);
  }
  int total = 0;
  for (int i = 0; i < n; ++i) total += list[i].weight;
  int r = random(total);
  for (int i = 0; i < n; ++i) {
    if (r < list[i].weight) return list[i].act;
    r -= list[i].weight;
  }
  return Act::LookAround;
}

void start(Act a, uint32_t now) {
  // Schwindel laesst sich nur durch Streicheln unterbrechen; Aufwachen laeuft immer zu Ende
  if (act == Act::Dizzy && a != Act::Petted) return;
  if (act == Act::WakeUp) {
    queued = a;
    return;
  }
  if (act == a) {
    again = true;
    return;
  }
  act = a;
  actStart = now;
  again = false;
}

// Jede Bedienung weckt Finn bzw. haelt ihn wach. 'wanted' wird ggf. nach dem Aufwachen abgespielt.
void interact(uint32_t now, Act wanted) {
  lastInteraction = now;
  scheduleIdle(now);
  // liegt gelangweilt herum (Ersatz-Animation "hinlegen"): erst aufstehen
  if (act == Act::Bored && !pets::has(pets::BORED)) {
    act = Act::None;
    start(Act::WakeUp, now);
    queued = wanted;
    return;
  }
  if (asleep || act == Act::FallAsleep) {
    const bool barelyDown = !asleep && now - actStart < seqDuration(Act::FallAsleep) / 3;
    asleep = false;
    act = Act::None;
    if (!barelyDown) {
      start(Act::WakeUp, now);
      queued = wanted;
      return;
    }
  }
  if (wanted != Act::None) start(wanted, now);
}

// x, y relativ zu Finns linker oberer Ecke
void add(uint16_t id, int x, int y) {
  if (opCount < MAX_OPS) ops[opCount++] = {id, (int8_t)(x + finnX), (int8_t)(y + finnY)};
}

// Gerade ein Leckerli verdient: es steigt kurz ueber dem Kopf auf
constexpr uint32_t TREAT_POP_MS = 1200;
uint32_t treatPopAt = 0;
bool treatPop = false;

void addTreatPop(uint32_t now) {
  if (!treatPop) return;
  const uint32_t t = now - treatPopAt;
  if (t >= TREAT_POP_MS) {
    treatPop = false;
    return;
  }
  add(EFFECT | (pets::treatIsBone() ? CAT_BONE : CAT_FISH), pets::headX() - 4, pets::headY() - 8 - (int)(t * 10 / TREAT_POP_MS));
}

// ---------- Bild zusammenstellen ----------
void build(uint32_t now) {
  // Laufende Animation fortschreiben
  if (act != Act::None) {
    if (now - actStart >= seqDuration(act)) {
      const Act finished = act;
      if (again) {
        actStart = now;
        again = false;
      } else {
        act = Act::None;
        if (finished == Act::FallAsleep) {
          asleep = true;
          sleepStart = now;
        } else if (finished == Act::WakeUp && queued != Act::None) {
          const Act next = queued;
          queued = Act::None;
          start(next, now);
        }
      }
    }
  }

  // Von selbst: einschlafen, ab und zu gaehnen oder umschauen
  if (act == Act::None && !asleep) {
    // Finn schlaeft, wenn der Standby beginnt (Einstellung "Standby nach"; 0 = bleibt wach)
    const uint32_t sleepAfter = settings::sleepDelayMs();
    if (sleepAfter != 0 && now - lastInteraction >= sleepAfter) {
      start(Act::FallAsleep, now);
    } else if ((int32_t)(now - nextIdleAction) >= 0) {
      start(chooseIdle(), now);
      scheduleIdle(now);
    }
  }

  if (asleep) {
    const pets::Clip &sleep = pets::clip(pets::SLEEP);
    const int step = ((now - sleepStart) / SLEEP_FRAME_MS) % max(sleep.count - 1, 1);  // letztes Bild = erstes
    add(sleep.frames[step], 0, 0);
    // zwei "Z" steigen nacheinander vom Kopf auf, erst klein, dann gross
    for (int k = 0; k < 2; ++k) {
      const uint32_t t = (now + k * 1600) % 3200;
      add(EFFECT | (t < 1600 ? CAT_ZZZ : CAT_ZZZ_BIG), pets::sleepHeadX() + t / 500,
          pets::sleepHeadY() - (int)(t / 150));
    }
    return;
  }

  if (act == Act::None) {
    addTreatPop(now);
    if ((int32_t)(now - nextBlink) >= 0) {
      blinkEnd = now + BLINK_MS;
      nextBlink = now + random(2500, 6000);
    }
    // Grundhaltung; Bild 1 von "idle" = Blinzeln
    const pets::Clip &idle = pets::clip(pets::IDLE);
    const bool blink = (int32_t)(blinkEnd - now) > 0 && idle.count > 1;
    add(idle.frames[blink ? 1 : 0], 0, 0);
    return;
  }

  const uint32_t t = now - actStart;
  const int step = min<int>(t / seqStepMs(act), seqLength(act) - 1);
  add(seqFrame(act, step), 0, 0);

  const int hx = pets::headX();
  const int hy = pets::headY();
  const bool bone = pets::treatIsBone();
  if (act == Act::Eat) {
    // Leckerli liegt vor den Pfoten und wird kleiner
    const uint32_t total = seqDuration(act);
    const uint16_t part = t < total * 2 / 5   ? (bone ? CAT_BONE : CAT_FISH)
                          : t < total * 3 / 4 ? (bone ? CAT_BONE_HALF : CAT_FISH_HALF)
                          : t < total * 19 / 20 ? (bone ? CAT_BONE_CRUMBS : CAT_FISH_CRUMBS)
                                               : 0xFFFF;
    if (part != 0xFFFF) add(EFFECT | part, hx - 8, pets::shadowY() - 5);
  } else if (act == Act::Play) {
    // Wollknaeuel rollt vor dem Tier hin und her
    const int range = max(pets::shadowRadius() * 2 - 6, 1);
    const int pos = (t / 45) % (2 * range);
    const int x = pets::shadowX() - pets::shadowRadius() + (pos < range ? pos : 2 * range - pos);
    add(EFFECT | ((t / 150) % 2 ? CAT_YARN_A : CAT_YARN_B), x, pets::shadowY() - 6);
  } else if (act == Act::Trick) {
    // zwei Sterne blitzen abwechselnd neben dem Kopf
    add(EFFECT | CAT_STAR, (t / 200) % 2 ? hx - 20 : hx + 12, (t / 200) % 2 ? hy - 2 : hy - 8);
  } else if (act == Act::Petted) {
    // drei Herzen steigen versetzt ueber dem Kopf auf
    static const int HEART_DX[] = {-16, 9, -5};
    for (int k = 0; k < 3; ++k) {
      const int ht = (int)t - k * 350;
      if (ht >= 0 && ht < 1100) add(EFFECT | CAT_HEART, hx + HEART_DX[k], hy + 8 - ht * 20 / 1100);
    }
  } else if (act == Act::Dizzy) {
    // drei Sterne kreisen ueber dem Kopf
    for (int k = 0; k < 3; ++k) {
      const float a = now * (2 * PI / 900.0f) + k * (2 * PI / 3);
      add(EFFECT | CAT_STAR, hx - 2 + (int)lroundf(12 * cosf(a)), hy - 13 + (int)lroundf(3 * sinf(a)));
    }
  }
  addTreatPop(now);
}

// ---------- Zeichnen ----------
// Farben des Tiers passend zum Licht des Hintergrunds einfaerben
void applyTint() {
  const uint8_t pct = background::tintPercent();
  const lv_color_t tint = lv_color_hex(background::tintColor());
  for (int i = 0; i < pets::paletteSize(); ++i) {
    const lv_color_t c = lv_color_hex(pets::paletteColor(i));
    petColors[i] = pct ? lv_color_mix(tint, c, pct * 255 / 100).full : c.full;
  }
}

// Weicher Schatten: innen volle Staerke, zum Rand hin schwaecher
void drawShadow() {
  const int pct = background::shadowPercent();
  if (!pct) return;
  const int cx = finnX + pets::shadowX();
  const int cy = finnY + pets::shadowY();
  const int rx = max(pets::shadowRadius(), 1);
  for (int y = cy - SHADOW_RY; y <= cy + SHADOW_RY; ++y) {
    if (y < 0 || y >= CANVAS) continue;
    for (int x = cx - rx; x <= cx + rx; ++x) {
      if (x < 0 || x >= CANVAS) continue;
      const float dx = (float)(x - cx) / rx;
      const float dy = (float)(y - cy) / SHADOW_RY;
      const float d = dx * dx + dy * dy;
      if (d > 1.0f) continue;
      const int strength = d < 0.45f ? pct : (d < 0.75f ? pct * 2 / 3 : pct / 3);
      lv_color_t c;
      c.full = canvas[y][x];
      canvas[y][x] = lv_color_mix(lv_color_black(), c, strength * 255 / 100).full;
    }
  }
}

void render(bool dark) {
  if (background::active()) {
    const uint16_t *bg = background::pixels();
    if (dark) {
      for (int i = 0; i < CANVAS * CANVAS; ++i) {
        lv_color_t c;
        c.full = bg[i];
        (&canvas[0][0])[i] = lv_color_mix(lv_color_black(), c, SLEEP_DARKEN).full;
      }
    } else {
      memcpy(canvas, bg, sizeof(canvas));
    }
    drawShadow();
  } else {
    memset(canvas, 0, sizeof(canvas));
  }
  for (int i = 0; i < opCount; ++i) {
    const Op &op = ops[i];
    if (op.id & EFFECT) {
      const CatPart &p = CAT_PARTS[op.id & ~EFFECT];
      for (int y = 0; y < p.h; ++y) {
        const int cy = op.y + y;
        if (cy < 0 || cy >= CANVAS) continue;
        for (int x = 0; x < p.w; ++x) {
          const int cx = op.x + x;
          const uint8_t c = p.px[y * p.w + x];
          if (c && cx >= 0 && cx < CANVAS) canvas[cy][cx] = effectColors[c];
        }
      }
    } else {
      const uint8_t *src = pets::frame(op.id);
      for (int y = 0; y < pets::SIZE; ++y) {
        const int cy = op.y + y;
        if (cy < 0 || cy >= CANVAS) continue;
        for (int x = 0; x < pets::SIZE; ++x) {
          const int cx = op.x + x;
          const uint8_t c = src[y * pets::SIZE + x];
          if (c && cx >= 0 && cx < CANVAS) canvas[cy][cx] = petColors[c];
        }
      }
    }
  }
  // vergroessern: jede Zeile einmal berechnen und dann kopieren
  for (int y = 0; y < CANVAS; ++y) {
    uint16_t *row = pixels + y * SCALE * IMG_SIZE;
    for (int x = 0; x < CANVAS; ++x) {
      const uint16_t c = canvas[y][x];
      for (int s = 0; s < SCALE; ++s) row[x * SCALE + s] = c;
    }
    for (int s = 1; s < SCALE; ++s) memcpy(row + s * IMG_SIZE, row, IMG_SIZE * sizeof(uint16_t));
  }
  lv_img_cache_invalidate_src(&dsc);
  lv_obj_invalidate(img);
}

void placeInfo();

void frame(uint32_t now, bool force) {
  if (!force && now - lastTick < TICK_MS) return;
  lastTick = now;
  bool bgChanged = background::update(now);
  if (pets::update() || pets::revision() != petRevision) {
    // anderes Tier: laufenden Ablauf beenden (die Bilder passen nicht mehr), Farben neu berechnen
    petRevision = pets::revision();
    act = Act::None;
    queued = Act::None;
    again = false;
    lookRevision = 0;
    bgChanged = true;
  }
  if (background::revision() != lookRevision) {
    lookRevision = background::revision();
    applyTint();
  }
  if (background::finnX() != finnX || background::finnY() != finnY) {
    finnX = background::finnX();
    finnY = background::finnY();
    placeInfo();
  }
  petcare::update(now, !asleep);
  opCount = 0;
  build(now);
  const bool dark = asleep && background::active();
  if (!force && !bgChanged && dark == drawnDark && opCount == drawnCount &&
      memcmp(ops, drawn, opCount * sizeof(Op)) == 0) {
    return;
  }
  memcpy(drawn, ops, opCount * sizeof(Op));
  drawnCount = opCount;
  drawnDark = dark;
  render(dark);
}

void fadeInfo(void *obj, int32_t opa) {
  lv_obj_set_style_opa(static_cast<lv_obj_t *>(obj), opa, 0);
}

uint16_t rgb565(uint32_t rgb) {
  return lv_color_hex(rgb).full;
}

constexpr int INFO_WIDTH = 100;
constexpr int INFO_PAD_X = 6;
constexpr int INFO_PAD_Y = 2;

// Info oben links ueber Finns Ruecken (rechts oben ist sein Kopf); wandert mit Finn
void placeInfo() {
  lv_obj_align(infoLabel, LV_ALIGN_CENTER, -46 + (finnX - background::FINN_DEFAULT) * SCALE,
               -58 + (finnY - background::FINN_DEFAULT) * SCALE);
}

}  // namespace

// Benutzung: zaehlt fuer Laune und Leckerlis; ein neues Leckerli steigt kurz ueber dem Kopf auf
static void earn(int steps) {
  if (petcare::onUse(steps)) {
    treatPopAt = millis();
    treatPop = true;
  }
}

namespace pet {

bool begin(lv_obj_t *screen) {
  pixels = static_cast<uint16_t *>(heap_caps_malloc(IMG_SIZE * IMG_SIZE * sizeof(uint16_t), MALLOC_CAP_SPIRAM));
  if (!pixels) return false;
  petRevision = pets::revision();
  applyTint();
  for (int i = 0; i < CAT_PALETTE_SIZE; ++i) effectColors[i] = rgb565(CAT_PALETTE[i]);

  layer = lv_obj_create(screen);
  lv_obj_remove_style_all(layer);
  lv_obj_set_size(layer, LV_PCT(100), LV_PCT(100));
  lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

  dsc = {};
  dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
  dsc.header.w = IMG_SIZE;
  dsc.header.h = IMG_SIZE;
  dsc.data_size = IMG_SIZE * IMG_SIZE * sizeof(uint16_t);
  dsc.data = reinterpret_cast<const uint8_t *>(pixels);
  memset(pixels, 0, dsc.data_size);

  img = lv_img_create(layer);
  lv_img_set_src(img, &dsc);
  lv_obj_center(img);

  infoLabel = lv_label_create(layer);
  lv_obj_set_style_text_font(infoLabel, &font_de_14, 0);
  lv_obj_set_style_text_align(infoLabel, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(infoLabel, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(infoLabel, INFO_WIDTH);
  // dunkles Feld hinter der Info, damit sie auf jedem Hintergrund lesbar ist (nur mit Hintergrund sichtbar)
  lv_obj_set_style_bg_color(infoLabel, lv_color_black(), 0);
  lv_obj_set_style_radius(infoLabel, 8, 0);
  lv_obj_set_style_pad_hor(infoLabel, INFO_PAD_X, 0);
  lv_obj_set_style_pad_ver(infoLabel, INFO_PAD_Y, 0);
  placeInfo();
  lv_obj_set_style_opa(infoLabel, LV_OPA_TRANSP, 0);
  lv_label_set_text(infoLabel, "");

  constexpr int DOT_SIZE = 6;
  constexpr int DOT_GAP = 12;
  for (int i = 0; i < MODE_COUNT; ++i) {
    lv_obj_t *dot = lv_obj_create(layer);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, DOT_SIZE, DOT_SIZE);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_align(dot, LV_ALIGN_CENTER, i * DOT_GAP - (MODE_COUNT - 1) * DOT_GAP / 2, 106);
    dots[i] = dot;
  }

  lv_obj_add_flag(layer, LV_OBJ_FLAG_HIDDEN);
  return true;
}

bool available() {
  return layer != nullptr;
}

void show() {
  if (!layer) return;
  const uint32_t now = millis();
  act = Act::None;
  again = false;
  queued = Act::None;
  asleep = false;
  lastInteraction = now;
  nextBlink = now + random(2000, 5000);
  blinkEnd = 0;
  scheduleIdle(now);
  lastTurnDir = 0;
  memset(reversalTimes, 0, sizeof(reversalTimes));
  lv_anim_del(infoLabel, fadeInfo);
  lv_obj_set_style_opa(infoLabel, LV_OPA_TRANSP, 0);
  lv_obj_clear_flag(layer, LV_OBJ_FLAG_HIDDEN);
  frame(now, true);
}

void hide() {
  if (!layer) return;
  lv_anim_del(infoLabel, fadeInfo);
  lv_obj_add_flag(layer, LV_OBJ_FLAG_HIDDEN);
}

void update() {
  if (!layer || lv_obj_has_flag(layer, LV_OBJ_FLAG_HIDDEN)) return;
  frame(millis(), false);
}

void info(const char *symbol, const char *text, lv_color_t color) {
  if (!layer) return;
  lv_label_set_text_fmt(infoLabel, "%s %s", symbol, text);
  lv_obj_set_style_text_color(infoLabel, color, 0);
  // Feld so breit wie der Text (hoechstens INFO_WIDTH, dann umbrechen)
  lv_point_t size;
  lv_txt_get_size(&size, lv_label_get_text(infoLabel), &font_de_14, 0, 0, INFO_WIDTH, LV_TEXT_FLAG_NONE);
  lv_obj_set_width(infoLabel, size.x + 2 * INFO_PAD_X);
  lv_obj_set_style_bg_opa(infoLabel, background::active() ? LV_OPA_60 : LV_OPA_TRANSP, 0);
  placeInfo();
  lv_anim_del(infoLabel, fadeInfo);
  lv_obj_set_style_opa(infoLabel, LV_OPA_COVER, 0);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, infoLabel);
  lv_anim_set_exec_cb(&a, fadeInfo);
  lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
  lv_anim_set_time(&a, INFO_FADE_MS);
  lv_anim_set_delay(&a, INFO_VISIBLE_MS);
  lv_anim_start(&a);
}

void setDots(int active, lv_color_t color) {
  if (!layer) return;
  for (int i = 0; i < MODE_COUNT; ++i) {
    lv_obj_set_style_bg_color(dots[i], i == active ? color : lv_color_hex(0x404040), 0);
  }
}

void react(Reaction r) {
  if (!layer) return;
  Act a = Act::None;
  switch (r) {
    case Reaction::Happy: a = Act::Happy; break;
    case Reaction::Annoyed: a = Act::Annoyed; break;
    case Reaction::LookUp: a = Act::LookUp; break;
    case Reaction::LookDown: a = Act::LookDown; break;
    case Reaction::Zoom: a = Act::Zoom; break;
    case Reaction::Mute: a = Act::Mute; break;
    case Reaction::Jump: a = Act::Jump; break;
  }
  if (r == Reaction::Jump || r == Reaction::Mute) earn(petcare::ACTION_STEPS);  // Knopf-Aktionen
  interact(millis(), a);
}

void turn(int steps) {
  if (!layer || steps == 0) return;
  const uint32_t now = millis();
  earn(abs(steps));
  const int dir = steps > 0 ? 1 : -1;
  // Richtungswechsel zaehlen; genug davon in kurzer Zeit -> schwindelig
  if (lastTurnDir != 0 && dir != lastTurnDir) {
    reversalTimes[reversalIndex] = now;
    reversalIndex = (reversalIndex + 1) % DIZZY_REVERSALS;
    const uint32_t oldest = reversalTimes[reversalIndex];  // der aelteste der letzten N Wechsel
    if (oldest != 0 && now - oldest <= DIZZY_WINDOW_MS) {
      memset(reversalTimes, 0, sizeof(reversalTimes));
      interact(now, Act::None);
      if (act != Act::WakeUp) {
        act = Act::Dizzy;  // ersetzt die laufende Reaktion sofort
        actStart = now;
        again = false;
      } else {
        queued = Act::Dizzy;
      }
    }
  }
  lastTurnDir = dir;
}

void poke() {
  if (!layer) return;
  interact(millis(), Act::None);
}

void stroke() {
  if (!layer) return;
  petcare::onPetted();
  interact(millis(), Act::Petted);
}

void feed() {
  if (!layer) return;
  const uint32_t now = millis();
  const lv_color_t color = lv_color_hex(0xFFC53D);
  char text[32];
  switch (petcare::feed()) {
    case petcare::FeedResult::Fed:
      interact(now, Act::Eat);
      snprintf(text, sizeof(text), "Lecker! Noch %d", petcare::treats());
      info(LV_SYMBOL_OK, text, color);
      break;
    case petcare::FeedResult::Full:
      interact(now, Act::Annoyed);  // dreht sich weg
      info("", "Satt!", color);
      break;
    case petcare::FeedResult::NoTreats:
      interact(now, Act::LookAround);
      snprintf(text, sizeof(text), "Kein Leckerli (noch %d Schritte)", petcare::stepsToNextTreat());
      info("", text, color);
      break;
  }
}

uint32_t ledColor() {
  return pets::petColor();
}

}  // namespace pet
