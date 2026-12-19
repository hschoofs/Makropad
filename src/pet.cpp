#include "pet.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

#include "background.h"
#include "cat_sprites.h"  // Herzen, Sterne, "Z"
#include "config.h"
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
  uint8_t alpha;  // 255 = deckend; Effekte koennen ein- und ausblenden
  uint8_t flip;   // 1 = Bild des Tiers zusaetzlich spiegeln (umgedreht beim Laufen); Effekte: 0
};
constexpr int MAX_OPS = 24;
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
  Eat, Trick, Play, Bored, Groom, Stretch, Sneeze, Startle, WatchUp, WatchDown, Watch, Swat, Walk, Leave, Arrive,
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
// einem Besucher nachschauen (ca. 5 s)
const int8_t WATCH_UP[] = {1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 0};
const int8_t WATCH_DOWN[] = {5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 5, 0};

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
    {pets::STRETCH, nullptr, 0, 1, false, 150},   // Stretch (Ersatz: gaehnt)
    {pets::SNEEZE, nullptr, 0, 1, false, 90},     // Sneeze (Ersatz: springt), Spruehwoelkchen
    {pets::STARTLE, nullptr, 0, 1, false, 110},   // Startle (Ersatz: schaut hoch und runter)
    {pets::LOOK, WATCH_UP, sizeof(WATCH_UP), 1, false, 260},      // WatchUp: Schmetterling nachschauen
    {pets::LOOK, WATCH_DOWN, sizeof(WATCH_DOWN), 1, false, 260},  // WatchDown: Vogel am Boden
    {pets::LOOK, nullptr, 0, 1, false, 100},      // Watch: folgt der Feder (Bild nach Federhoehe, siehe buildPose)
    {pets::SWAT, nullptr, 0, 1, false, 80},       // Swat: tatzt nach der Feder (Ersatz: springt)
    {pets::WALK, nullptr, 0, 1, false, 90},       // Walk: Ablauf siehe walkPose (nur mit eigener Animation)
    {pets::WALK, nullptr, 0, 1, false, 90},       // Leave: steht auf und laeuft aus dem Bild (Tier wechseln)
    {pets::WALK, nullptr, 0, 1, false, 90},       // Arrive: laeuft herein und setzt sich
};
static_assert(sizeof(SEQS) / sizeof(SEQS[0]) == (int)Act::Count, "SEQS passt nicht zu Act");

Act act = Act::None;
uint32_t actStart = 0;
Act after = Act::None;    // folgt, wenn der laufende Ablauf zu Ende ist (z. B. erschrecken -> nachschauen)
bool napping = false;     // Nickerchen (kein Standby): Hintergrund bleibt hell, wacht von selbst auf
uint32_t napEnd = 0;

// ---------- Zufaellige Ereignisse ----------
// Besucher und Fundstuecke laufen als eigene Ebene ueber dem Tier, unabhaengig vom Ablauf des Tiers
enum class Visitor : uint8_t { None, Butterfly, Bird, Sock, Yarn };
Visitor visitor = Visitor::None;
uint32_t visitStart = 0;
Visitor playItem = Visitor::Yarn;  // womit es beim Spielen spielt

constexpr uint32_t BUTTERFLY_MS = 6000;
constexpr uint32_t BIRD_MS = 7500;
constexpr uint32_t BIRD_LAND_MS = 1200;     // anfliegen
constexpr uint32_t BIRD_LEAVE_MS = 1300;    // wegfliegen
constexpr uint32_t DROP_MS = 700;           // Fundstueck faellt herunter
constexpr uint32_t ITEM_TIMEOUT_MS = 15000; // liegt es so lange unbeachtet, verschwindet es
constexpr uint32_t NAP_AFTER_MS = 3 * 60 * 1000UL;  // Nickerchen erst nach so langer Ruhe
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

// Laufen: "walk" Bilder 0-8 = aufstehen (0 = Grundhaltung, 8 = steht), ab 9 = Schrittfolge (Schleife).
// Ablauf: aufstehen, WALK_RANGE Schritte vorwaerts, umdrehen, 2 * WALK_RANGE zurueck, umdrehen,
// WALK_RANGE bis zur Mitte, hinsetzen. Pro Schritt ein Pixel.
constexpr int WALK_STAND = 9;
constexpr int WALK_RANGE = 8;
constexpr int WALK_STEPS = 4 * WALK_RANGE;
// Tiere wechseln: das alte laeuft in Blickrichtung hinaus, das neue kommt von der anderen Seite herein
constexpr int WALK_FAST = 2;                   // Pixel pro Schritt
constexpr int EXIT_PX = background::SIZE;      // danach ist das Tier sicher ganz draussen
constexpr int EXIT_STEPS = EXIT_PX / WALK_FAST;
constexpr uint32_t HIDDEN_MAX_MS = 4000;       // laedt das neue Tier nicht, kommt das alte zurueck

bool canWalk() {
  return pets::has(pets::WALK) && pets::clip(pets::WALK).count > WALK_STAND;
}

int seqLength(Act a) {
  const Seq &s = SEQS[(int)a];
  if (a == Act::Walk) return 2 * WALK_STAND + WALK_STEPS;
  if (a == Act::Leave) return WALK_STAND + EXIT_STEPS;
  if (a == Act::Arrive) return EXIT_STEPS + 1 + WALK_STAND;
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
// Besucher (Visitor) und Nickerchen (FallAsleep) sind seltene Eintraege derselben Auswahl.
struct Choice {
  Act act;
  uint8_t weight;
  Visitor visitor;
};

Choice chooseIdle(uint32_t now) {
  const uint8_t groom = pets::has(pets::GROOM) ? 2 : 0;
  const uint8_t walk = canWalk() ? 2 : 0;
  const bool rested = now - lastInteraction >= NAP_AFTER_MS;  // lange in Ruhe gelassen
  const Choice happy[] = {{Act::Trick, 3}, {Act::Play, 3}, {Act::LookAround, 2}, {Act::Yawn, 1},
                          {Act::Groom, groom}, {Act::Stretch, 1}, {Act::Sneeze, 1}, {Act::Walk, walk},
                          {Act::None, 1, Visitor::Sock}};
  const Choice content[] = {{Act::LookAround, 3}, {Act::Yawn, 2}, {Act::Play, 1}, {Act::Groom, groom},
                            {Act::Stretch, 1}, {Act::Sneeze, 1}, {Act::Walk, uint8_t(walk / 2)},
                            {Act::FallAsleep, uint8_t(rested ? 1 : 0)},
                            {Act::None, 1, Visitor::Sock}};
  const Choice bored[] = {{Act::Bored, 4}, {Act::Yawn, 3}, {Act::LookAround, 1}, {Act::Stretch, 1},
                          {Act::FallAsleep, uint8_t(rested ? 2 : 0)},
                          {Act::None, 1, Visitor::Yarn}};
  const Choice *list = content;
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
    if (r < list[i].weight) return list[i];
    r -= list[i].weight;
  }
  return {Act::LookAround, 1};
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
  after = Act::None;  // Bedienung geht vor (Besucher fliegen trotzdem zu Ende)
  napping = false;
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
      // ohne eigenen Wunsch streckt es sich manchmal nach dem Aufwachen
      queued = wanted != Act::None ? wanted : (random(3) == 0 ? Act::Stretch : Act::None);
      return;
    }
  }
  if (wanted != Act::None) start(wanted, now);
}

// x, y relativ zu Finns linker oberer Ecke
void add(uint16_t id, int x, int y, uint8_t alpha = 255, uint8_t flip = 0) {
  if (opCount < MAX_OPS) ops[opCount++] = {id, (int8_t)(x + finnX), (int8_t)(y + finnY), alpha, flip};
}

// Beim Laufen: Versatz des Tiers und seines Schattens (sonst Schatten wie im Tier angegeben)
int poseDx = 0;
bool shadowMoved = false;
int poseShadowX = 0;
bool noShadow = false;  // Tier ist gerade ausserhalb des Bilds

// Tiere wechseln
uint32_t lastSwap = 0;
bool swapping = false;       // gewechselt, das neue Tier soll hereinkommen
bool swapAfterJump = false;  // Tier ohne "walk": nach dem Sprung wechseln
bool petHidden = false;      // ausserhalb des Bilds, waehrend das neue Tier laedt
uint32_t hiddenSince = 0;

// Mitte des Koerpers (Bildschirm-Richtung) im Bild 'index', fuer das Umdrehen auf der Stelle
int bodyCenter(uint16_t index) {
  const uint8_t *src = pets::frame(index);
  int lo = pets::SIZE, hi = -1;
  for (int y = 0; y < pets::SIZE; ++y)
    for (int x = 0; x < pets::SIZE; ++x)
      if (src[y * pets::SIZE + x]) {
        lo = min(lo, x);
        hi = max(hi, x);
      }
  if (hi < 0) return pets::SIZE / 2;
  const int c = (lo + hi) / 2;
  return pets::mirrored() ? pets::SIZE - 1 - c : c;
}

// Schrittbild k der Schrittfolge, um dx verschoben; umgedreht = gespiegelt, Koerper bleibt an seinem Platz
void addWalking(const pets::Clip &c, int k, int dx, bool turned) {
  const int cycle = c.count - WALK_STAND;
  const int center = bodyCenter(c.frames[WALK_STAND]);
  const int shift = turned ? 2 * center - (pets::SIZE - 1) : 0;
  poseDx = dx;
  add(c.frames[WALK_STAND + k % cycle], dx + shift, 0, 255, turned ? 1 : 0);
  shadowMoved = true;
  poseShadowX = center + dx;
}

constexpr int FORWARD = config::PET_FACE_LEFT ? -1 : 1;  // Blickrichtung auf dem Display

void leavePose(int step) {
  const pets::Clip &c = pets::clip(pets::WALK);
  if (step < WALK_STAND) {
    add(c.frames[step], 0, 0);
    return;
  }
  const int k = step - WALK_STAND;
  addWalking(c, k, FORWARD * min(WALK_FAST * (k + 1), EXIT_PX), false);
}

void arrivePose(int step) {
  const pets::Clip &c = pets::clip(pets::WALK);
  if (step > EXIT_STEPS) {
    // hinsetzen: Aufstehen rueckwaerts
    add(c.frames[constrain(WALK_STAND - 1 - (step - EXIT_STEPS - 1), 0, WALK_STAND - 1)], 0, 0);
    return;
  }
  addWalking(c, step, -FORWARD * WALK_FAST * (EXIT_STEPS - step), false);
}

// Zum naechsten Tier wechseln; ist das alte hinausgelaufen, bleibt das Bild leer, bis das neue geladen ist
void swapPet(uint32_t now, bool walkedOut) {
  lastSwap = now;
  if (settings::nextPet()) {
    swapping = true;
    petHidden = walkedOut;
    hiddenSince = now;
  } else if (walkedOut) {
    start(Act::Arrive, now);  // kein anderes Tier: das alte kommt zurueck
  }
}

bool swapDue(uint32_t now) {
  const uint32_t every = settings::petSwapMs();
  return every != 0 && now - lastSwap >= every && visitor == Visitor::None;
}

void walkPose(int step) {
  const pets::Clip &c = pets::clip(pets::WALK);
  if (step < WALK_STAND || step >= WALK_STAND + WALK_STEPS) {
    // aufstehen bzw. hinsetzen (rueckwaerts)
    const int i = step < WALK_STAND ? step : 2 * WALK_STAND + WALK_STEPS - 1 - step;
    add(c.frames[constrain(i, 0, WALK_STAND - 1)], 0, 0);
    return;
  }
  const int k = step - WALK_STAND;
  int pos;  // Pixel in Blickrichtung
  bool turned = false;
  if (k < WALK_RANGE) {
    pos = k + 1;
  } else if (k < 3 * WALK_RANGE) {
    pos = WALK_RANGE - (k - WALK_RANGE + 1);
    turned = true;
  } else {
    pos = -WALK_RANGE + (k - 3 * WALK_RANGE + 1);
  }
  addWalking(c, k, FORWARD * pos, turned);
}

// Deckkraft fuer etwas, das ueber p = 0..1 lebt: einblenden bis fadeIn, ausblenden ab 1 - fadeOut
uint8_t fadeAlpha(float p, float fadeIn, float fadeOut) {
  float a = 1.0f;
  if (fadeIn > 0 && p < fadeIn) a = p / fadeIn;
  if (fadeOut > 0 && p > 1.0f - fadeOut) a = min(a, (1.0f - p) / fadeOut);
  return (uint8_t)constrain((int)(a * 255), 0, 255);
}

// Effekt neben einem Ankerpunkt (Kopf): dx gilt fuer ein nach rechts schauendes Tier,
// schaut es nach links, liegt der Effekt spiegelbildlich auf der anderen Seite
void addAt(uint16_t part, int anchorX, int dx, int y, uint8_t alpha = 255) {
  const int x = config::PET_FACE_LEFT ? anchorX - dx - CAT_PARTS[part].w + 1 : anchorX + dx;
  add(EFFECT | part, x, y, alpha);
}

// ---------- Streicheln: Herzen ----------
// ploppen nacheinander ueber dem Kopf auf (erst klein, dann gross), steigen schaukelnd und verblassen
constexpr uint32_t HEART_LIFE_MS = 1300;
constexpr uint32_t HEART_GAP_MS = 380;
constexpr int HEART_COUNT = 4;
uint32_t heartsAt = 0;
bool hearts = false;

void addHearts(uint32_t now) {
  if (!hearts) return;
  const uint32_t t = now - heartsAt;
  if (t >= HEART_LIFE_MS + (HEART_COUNT - 1) * HEART_GAP_MS) {
    hearts = false;
    return;
  }
  // linke Kante, fuer ein nach rechts schauendes Tier; negativ = zum Ruecken hin (zur Bildmitte)
  static const int8_t HEART_DX[HEART_COUNT] = {-10, -2, -7, 1};
  for (int k = 0; k < HEART_COUNT; ++k) {
    const int ht = (int)t - k * (int)HEART_GAP_MS;
    if (ht < 0 || ht >= (int)HEART_LIFE_MS) continue;
    const float p = (float)ht / HEART_LIFE_MS;
    const bool small = ht < 140;
    const int sway = (int)lroundf(1.5f * sinf(p * 2 * PI + k * 1.7f));
    const int y = pets::headY() - 6 - (int)(p * 13) - (small ? 0 : 1);
    addAt(small ? CAT_HEART_S : CAT_HEART_L, pets::headX(), HEART_DX[k] + (small ? 1 : 0) + sway, y,
          fadeAlpha(p, 0.0f, 0.4f));
  }
}

// ---------- Scrollen: Feder an einem Faden ----------
// Haengt vor dem Tier, wandert mit jedem Rastschritt hoch/runter; das Tier folgt ihr mit dem Kopf und tatzt ab und zu.
constexpr uint32_t TOY_MS = 4000;          // so lange nach dem letzten Drehen bleibt sie
constexpr int TOY_STEP = 3;                // Pixel je Rastschritt
constexpr int TOY_DX = 7;                  // linke Kante vor dem Kopf (fuer ein nach rechts schauendes Tier)
constexpr uint32_t SWAT_PAUSE_MS = 2200;   // mindestens so lange zwischen zwei Tatzen
uint32_t toyLast = 0;
bool toyOn = false;
float toyY = 0;      // Mitte der Feder (senkrecht)
int toyTarget = 0;
uint32_t toyTick = 0;
uint32_t nextSwat = 0;
bool restSwatDone = false;

constexpr int FEATHER_QUILL_X = 2;  // Spalte des Kiels im Bild der Feder (dort haengt der Faden)
int toyMin() { return pets::headY() - 4; }
int toyMax() { return pets::shadowY() - 3 - CAT_PARTS[CAT_FEATHER].h / 2; }  // Spitze knapp ueber dem Boden
bool toyActive(uint32_t now) { return toyOn && now - toyLast < TOY_MS; }

void addToy(uint32_t now) {
  if (!toyActive(now)) {
    toyOn = false;
    return;
  }
  // weich hinterherziehen
  const float dt = min<float>((now - toyTick) / 30.0f, 4.0f);
  toyTick = now;
  const float lag = toyTarget - toyY;
  toyY += lag * min(0.35f * dt, 1.0f);
  const int sway = (int)lroundf(1.2f * sinf(now / 260.0f) - constrain(lag * 0.3f, -2.0f, 2.0f));
  const int y = (int)lroundf(toyY) - CAT_PARTS[CAT_FEATHER].h / 2;
  const int fx = config::PET_FACE_LEFT ? pets::headX() - TOY_DX - CAT_PARTS[CAT_FEATHER].w + 1 + sway
                                       : pets::headX() + TOY_DX + sway;
  // Faden von oben bis zum Kiel
  const int threadX = fx + FEATHER_QUILL_X;
  const int threadH = CAT_PARTS[CAT_THREAD].h;
  for (int ty = y - threadH; ty > -finnY - threadH; ty -= threadH) add(EFFECT | CAT_THREAD, threadX, ty);
  add(EFFECT | CAT_FEATHER, fx, y);
}

// Bild aus "look" passend zur Federhoehe: 1-3 hoch, 0 geradeaus, 5-7 runter
uint16_t watchFrame() {
  const pets::Clip &look = pets::clip(pets::LOOK);
  if (!pets::has(pets::LOOK) || look.count < 8) return look.frames[0];
  const int rel = (int)lroundf(toyY) - pets::headY();  // Federmitte gegenueber dem Kopf
  int f = 0;
  if (rel < -2) {
    f = min(3, 1 + (-rel - 2) / 4);
  } else if (rel > 8) {
    f = 4 + min(3, 1 + (rel - 8) / 7);
  }
  return look.frames[f];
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
  addAt(pets::treatIsBone() ? CAT_BONE : CAT_FISH, pets::headX(), -4, pets::headY() - 8 - (int)(t * 10 / TREAT_POP_MS));
}

// Besucher/Fundstueck starten: das Tier erschrickt und schaut nach bzw. spielt damit
void startVisit(Visitor v, uint32_t now) {
  visitor = v;
  visitStart = now;
  petcare::onEvent();
  if (v == Visitor::Sock || v == Visitor::Yarn) {
    playItem = v;
    start(Act::Startle, now);
    after = Act::Play;
  } else {
    start(Act::Startle, now);
    after = v == Visitor::Butterfly ? Act::WatchUp : Act::WatchDown;
  }
}

void addVisitor(uint32_t now) {
  const uint32_t t = now - visitStart;
  const int ground = pets::shadowY();
  switch (visitor) {
    case Visitor::None:
      return;
    case Visitor::Butterfly: {
      // flattert in Wellen von links nach rechts ueber den Kopf
      if (t >= BUTTERFLY_MS) break;
      const int x = -finnX - 6 + (int)((CANVAS + 12) * t / BUTTERFLY_MS);  // quer ueber das ganze Bild
      const int y = max(pets::headY() - 18 + (int)lroundf(5 * sinf(t * (2 * PI / 1400.0f))), -finnY);
      add(EFFECT | ((t / 110) % 2 ? CAT_BUTTERFLY_A : CAT_BUTTERFLY_B), x, y);
      return;
    }
    case Visitor::Bird: {
      // landet links neben dem Tier, pickt, fliegt wieder weg
      if (t >= BIRD_MS) break;
      const int gx = pets::shadowX() - pets::shadowRadius() - 10;
      const int gy = ground - 5;
      if (t < BIRD_LAND_MS) {
        const int k = 100 - (int)(100 * t / BIRD_LAND_MS);  // 100 -> 0
        add(EFFECT | CAT_BIRD_FLY, gx - k * 20 / 100, gy - k * (gy + finnY + 6) / 100);
      } else if (t < BIRD_MS - BIRD_LEAVE_MS) {
        const uint32_t g = t - BIRD_LAND_MS;
        const int hop = (g / 1500) % 2;  // ab und zu ein Hupfer zur Seite
        add(EFFECT | ((g / 380) % 3 == 1 ? CAT_BIRD_PECK : CAT_BIRD_STAND), gx + hop, gy);
      } else {
        const int k = (int)(100 * (t - (BIRD_MS - BIRD_LEAVE_MS)) / BIRD_LEAVE_MS);  // 0 -> 100
        add(EFFECT | CAT_BIRD_FLY, gx - k * 20 / 100, gy - k * (gy + finnY + 6) / 100);
      }
      return;
    }
    case Visitor::Sock:
    case Visitor::Yarn: {
      // faellt herunter, springt einmal auf und bleibt liegen, bis das Tier damit spielt
      if (act == Act::Play || t >= ITEM_TIMEOUT_MS) break;
      const int x = pets::shadowX() - pets::shadowRadius();
      const int rest = ground - 6;
      int y = rest;
      if (t < DROP_MS * 2 / 3) {
        y = -finnY - 6 + (int)((rest + finnY + 6) * t / (DROP_MS * 2 / 3));
      } else if (t < DROP_MS) {
        y = rest - 3 + abs((int)(t - DROP_MS * 5 / 6)) * 3 / (int)(DROP_MS / 6);  // kleiner Hupfer
      }
      add(EFFECT | (visitor == Visitor::Sock ? CAT_SOCK : CAT_YARN_A), x, min(y, rest));
      return;
    }
  }
  visitor = Visitor::None;
}

// ---------- Bild zusammenstellen ----------
void buildPose(uint32_t now);

void build(uint32_t now) {
  poseDx = 0;
  shadowMoved = false;
  noShadow = false;
  buildPose(now);
  // Einblendungen zuletzt, damit sie ueber dem Tier liegen
  if (!asleep) {
    addVisitor(now);
    addToy(now);
    addHearts(now);
    addTreatPop(now);
  }
}

void buildPose(uint32_t now) {
  // Feder: zuschauen, solange sie da ist; liegt sie still, tatzt das Tier einmal danach
  if (act == Act::Watch) {
    if (!toyActive(now)) {
      act = Act::None;
    } else if (!restSwatDone && now - toyLast > 1500 && (int32_t)(now - nextSwat) >= 0) {
      restSwatDone = true;
      nextSwat = now + SWAT_PAUSE_MS;
      start(Act::Swat, now);
      after = Act::Watch;
    }
  } else if (act == Act::None && !asleep && toyActive(now)) {
    act = Act::Watch;
    actStart = now;
  }

  // Laufende Animation fortschreiben
  if (act != Act::None && act != Act::Watch) {
    if (now - actStart >= seqDuration(act)) {
      const Act finished = act;
      if (again) {
        actStart = now;
        again = false;
      } else {
        act = Act::None;
        if (finished == Act::Leave || (finished == Act::Jump && swapAfterJump)) {
          swapAfterJump = false;
          swapPet(now, finished == Act::Leave);
        } else if (finished == Act::FallAsleep) {
          asleep = true;
          sleepStart = now;
        } else if (finished == Act::WakeUp && queued != Act::None) {
          const Act next = queued;
          queued = Act::None;
          start(next, now);
        } else if (after != Act::None) {
          const Act next = after;
          after = Act::None;
          start(next, now);
        }
      }
    }
  }

  // Tier ist hinausgelaufen: leeres Bild, bis das neue geladen ist (siehe frame())
  if (petHidden) {
    if (act != Act::None) {
      petHidden = false;  // Bedienung: das Tier ist sofort wieder da
    } else if (now - hiddenSince > HIDDEN_MAX_MS) {
      petHidden = false;
      swapping = false;
      start(canWalk() ? Act::Arrive : Act::Happy, now);
    } else {
      noShadow = true;
      return;
    }
  }

  // Von selbst: einschlafen, Tier wechseln, ab und zu gaehnen oder umschauen
  if (act == Act::None && !asleep) {
    // Finn schlaeft, wenn der Standby beginnt (Einstellung "Standby nach"; 0 = bleibt wach)
    const uint32_t sleepAfter = settings::sleepDelayMs();
    if (sleepAfter != 0 && now - lastInteraction >= sleepAfter) {
      start(Act::FallAsleep, now);
    } else if (swapDue(now)) {
      // laeuft hinaus (ohne eigenes "walk": springt), dann kommt das naechste Tier
      if (canWalk()) {
        start(Act::Leave, now);
      } else {
        swapAfterJump = true;
        start(Act::Jump, now);
      }
    } else if ((int32_t)(now - nextIdleAction) >= 0) {
      const Choice c = chooseIdle(now);
      if (c.visitor != Visitor::None) {
        // ein Eintrag fuer alle Besucher (ca. alle 5 min); das Fundstueck haengt von der Laune ab
        const Visitor kinds[] = {Visitor::Butterfly, Visitor::Bird, c.visitor};
        startVisit(kinds[random(3)], now);
      } else {
        if (c.act == Act::Play) playItem = Visitor::Yarn;
        if (c.act == Act::FallAsleep) {
          napping = true;  // Nickerchen: 1-3 min
          napEnd = now + seqDuration(Act::FallAsleep) + random(60000, 180000);
        }
        start(c.act, now);
      }
      scheduleIdle(now);
    }
  }

  // Nickerchen: wird es Standby-Zeit, geht es in den richtigen Schlaf ueber (Hintergrund dunkel).
  // Sonst wacht es von selbst auf und streckt sich.
  if (asleep && napping) {
    const uint32_t sleepAfter = settings::sleepDelayMs();
    if (sleepAfter != 0 && now - lastInteraction >= sleepAfter) {
      napping = false;
    } else if ((int32_t)(now - napEnd) >= 0) {
      napping = false;
      asleep = false;
      start(Act::WakeUp, now);
      queued = Act::Stretch;
      scheduleIdle(now);
    }
  }

  if (asleep) {
    // Tier wechseln im Schlaf: ohne Uebergang, das neue Tier schlaeft weiter (laedt beim naechsten Bild)
    if (act == Act::None && swapDue(now)) {
      lastSwap = now;
      settings::nextPet();
    }
    const pets::Clip &sleep = pets::clip(pets::SLEEP);
    const int step = ((now - sleepStart) / SLEEP_FRAME_MS) % max(sleep.count - 1, 1);  // letztes Bild = erstes
    add(sleep.frames[step], 0, 0);
    // "Z" steigen nacheinander vom Kopf auf: wachsen, schaukeln leicht zur Bildmitte hin, blenden ein und aus
    constexpr uint32_t Z_LIFE_MS = 2800;
    for (int k = 0; k < 2; ++k) {
      const uint32_t zt = (now - sleepStart + k * Z_LIFE_MS / 2) % Z_LIFE_MS;
      const float p = (float)zt / Z_LIFE_MS;
      const uint16_t part = p < 0.3f ? CAT_Z_S : (p < 0.62f ? CAT_Z_M : CAT_Z_L);
      const int dx = -2 - (int)(p * 7) + (int)lroundf(1.5f * sinf(p * 3 * PI));
      const int y = pets::sleepHeadY() - 4 - (int)(p * 18) - CAT_PARTS[part].h;
      addAt(part, pets::sleepHeadX(), dx, y, fadeAlpha(p, 0.15f, 0.3f));
    }
    return;
  }

  if (act == Act::None) {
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

  if (act == Act::Watch) {
    add(watchFrame(), 0, 0);
    return;
  }

  const uint32_t t = now - actStart;
  const int step = min<int>(t / seqStepMs(act), seqLength(act) - 1);
  if (act == Act::Walk) {
    walkPose(step);
    return;
  }
  if (act == Act::Leave) {
    leavePose(step);
    return;
  }
  if (act == Act::Arrive) {
    arrivePose(step);
    return;
  }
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
    if (part != 0xFFFF) addAt(part, hx, -8, pets::shadowY() - 5);
  } else if (act == Act::Play) {
    // Wollknaeuel rollt vor dem Tier hin und her
    const int range = max(pets::shadowRadius() * 2 - 6, 1);
    const int pos = (t / 45) % (2 * range);
    const int x = pets::shadowX() - pets::shadowRadius() + (pos < range ? pos : 2 * range - pos);
    const uint16_t item = playItem == Visitor::Sock ? CAT_SOCK : ((t / 150) % 2 ? CAT_YARN_A : CAT_YARN_B);
    add(EFFECT | item, x, pets::shadowY() - 6);
  } else if (act == Act::Trick) {
    // zwei Sterne blitzen abwechselnd neben dem Kopf
    addAt(CAT_STAR, hx, (t / 200) % 2 ? -20 : 12, (t / 200) % 2 ? hy - 2 : hy - 8);
  } else if (act == Act::Dizzy) {
    // drei Sterne kreisen ueber dem Kopf
    for (int k = 0; k < 3; ++k) {
      const float a = now * (2 * PI / 900.0f) + k * (2 * PI / 3);
      addAt(CAT_STAR, hx, -2 + (int)lroundf(12 * cosf(a)), hy - 13 + (int)lroundf(3 * sinf(a)));
    }
  } else if (act == Act::Sneeze) {
    // Spruehwoelkchen vor der Nase in der zweiten Haelfte
    const uint32_t half = seqDuration(act) / 2;
    if (t >= half) addAt(CAT_PUFF, hx, 8 + (int)((t - half) / 90), hy + 2);
  }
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
  if (noShadow) return;
  const int cx = finnX + (shadowMoved ? poseShadowX : pets::shadowX());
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
          if (!c || cx < 0 || cx >= CANVAS) continue;
          if (op.alpha == 255) {
            canvas[cy][cx] = effectColors[c];
          } else {
            lv_color_t fg, bg;
            fg.full = effectColors[c];
            bg.full = canvas[cy][cx];
            canvas[cy][cx] = lv_color_mix(fg, bg, op.alpha).full;
          }
        }
      }
    } else {
      const uint8_t *src = pets::frame(op.id);
      const bool flip = pets::mirrored() != (op.flip != 0);
      for (int y = 0; y < pets::SIZE; ++y) {
        const int cy = op.y + y;
        if (cy < 0 || cy >= CANVAS) continue;
        for (int x = 0; x < pets::SIZE; ++x) {
          const int cx = op.x + x;
          const uint8_t c = src[y * pets::SIZE + (flip ? pets::SIZE - 1 - x : x)];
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
    // Einschlafen und Aufwachen laufen mit dem neuen Tier weiter (Wechsel im Schlaf)
    if (act != Act::FallAsleep && act != Act::WakeUp) act = Act::None;
    queued = Act::None;
    again = false;
    lookRevision = 0;
    bgChanged = true;
    lastSwap = now;  // auch bei Wahl von Hand: der naechste Wechsel erst nach der vollen Zeit
    if (swapping) {
      // automatischer Wechsel: das neue Tier kommt herein (ohne eigenes "walk": freut sich)
      swapping = false;
      petHidden = false;
      start(canWalk() ? Act::Arrive : Act::Happy, now);
    }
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
  const bool dark = asleep && !napping && background::active();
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

// Info oben ueber dem Ruecken, auf der Seite gegenueber dem Kopf; wandert mit dem Tier
void placeInfo() {
  lv_obj_align(infoLabel, LV_ALIGN_CENTER, (config::PET_FACE_LEFT ? 46 : -46) + (finnX - background::FINN_DEFAULT) * SCALE,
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
  after = Act::None;
  asleep = false;
  napping = false;
  visitor = Visitor::None;
  toyOn = false;
  hearts = false;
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

void sleepTick() {
  if (!layer) return;
  const uint32_t now = millis();
  // Display aus: das Tier schlaeft (bzw. ist beim Einschlafen stehen geblieben)
  if (swapDue(now)) {
    lastSwap = now;
    settings::nextPet();
  }
  pets::update();  // unsichtbar laden; frame() gleicht beim Aufwachen Farben und Stand ab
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

// Feder einen Schritt hoch (-1) oder runter (+1); erscheint auf Kopfhoehe
void playToy(int dir) {
  if (!layer) return;
  const uint32_t now = millis();
  interact(now, Act::None);
  if (!toyActive(now)) {
    toyY = pets::headY() + 2;
    toyTarget = (int)toyY;
    toyTick = now;
  }
  toyOn = true;
  toyLast = now;
  restSwatDone = false;
  toyTarget = constrain(toyTarget + dir * TOY_STEP, toyMin(), toyMax());
  if (asleep) return;  // wacht gerade auf; danach schaut es von selbst zu
  if (act == Act::WakeUp) {
    queued = Act::Watch;
    return;
  }
  // Feder in Pfotenhoehe: ab und zu danach tatzen
  if (act == Act::Watch && toyTarget > pets::headY() + 12 && (int32_t)(now - nextSwat) >= 0 && random(3) == 0) {
    nextSwat = now + SWAT_PAUSE_MS;
    start(Act::Swat, now);
    after = Act::Watch;
    return;
  }
  if (act != Act::Watch && act != Act::Swat && act != Act::Dizzy && act != Act::FallAsleep) {
    act = Act::Watch;
    actStart = now;
    again = false;
  }
}

void react(Reaction r) {
  if (!layer) return;
  Act a = Act::None;
  switch (r) {
    case Reaction::Happy: a = Act::Happy; break;
    case Reaction::Annoyed: a = Act::Annoyed; break;
    case Reaction::LookUp:
      playToy(-1);
      return;
    case Reaction::LookDown:
      playToy(1);
      return;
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
  const uint32_t now = millis();
  petcare::onPetted();
  interact(now, Act::Petted);
  if (!hearts) {
    hearts = true;
    heartsAt = now;
  }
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
