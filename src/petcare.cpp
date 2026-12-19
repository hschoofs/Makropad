#include "petcare.h"

#include <Preferences.h>

namespace {

using namespace petcare;

constexpr int MOOD_START = 70;
constexpr int HAPPY_FROM = 75;   // ab hier "fröhlich"
constexpr int BORED_BELOW = 45;  // darunter "gelangweilt"

constexpr uint32_t DECAY_MS = 5 * 60 * 1000UL;  // -1 Laune je 5 min wach (12 pro Stunde)
constexpr int PET_GAIN = 4;                     // Streicheln
constexpr int PET_BUDGET = 20;                  // hoechstens so viel Laune durch Streicheln ...
constexpr uint32_t PET_BUDGET_MS = 10 * 60 * 1000UL;  // ... je 10 min (Dauertippen bringt nichts)
constexpr int FEED_GAIN = 15;
constexpr int EVENT_GAIN = 2;                    // Besucher, Fundstueck
constexpr int USE_STEPS_PER_MOOD = 100;          // Benutzung: +1 Laune je 100 Schritte (Spielen nebenbei)
constexpr int FULL_AT = 3;                       // so viele Leckerlis kurz hintereinander -> satt
constexpr uint32_t DIGEST_MS = 20 * 60 * 1000UL;  // ein Leckerli ist nach 20 min verdaut
constexpr uint32_t SAVE_AFTER_MS = 60 * 1000UL;  // hoechstens einmal pro Minute speichern

int moodValue = MOOD_START;
int treatCount = 0;
int treatSteps = 0;  // Fortschritt zum naechsten Leckerli
int moodSteps = 0;   // Fortschritt zum naechsten Laune-Punkt durch Benutzung
int fullness = 0;    // zuletzt gefressene Leckerlis (werden verdaut)

uint32_t awakeMs = 0;  // wache Zeit seit dem letzten Laune-Abzug
uint32_t lastUpdate = 0;
uint32_t digestAt = 0;
int petGained = 0;
uint32_t petWindowStart = 0;

bool dirty = false;
uint32_t lastSave = 0;
Preferences prefs;

void addMood(int delta) {
  const int next = constrain(moodValue + delta, MOOD_MIN, MOOD_MAX);
  if (next != moodValue) {
    moodValue = next;
    dirty = true;
  }
}

void save() {
  prefs.begin("petcare", false);
  prefs.putUChar("mood", moodValue);
  prefs.putUChar("treats", treatCount);
  prefs.putUChar("tsteps", treatSteps);
  prefs.end();
  dirty = false;
  lastSave = millis();
}

}  // namespace

namespace petcare {

void begin() {
  prefs.begin("petcare", true);
  moodValue = constrain(prefs.getUChar("mood", MOOD_START), MOOD_MIN, MOOD_MAX);
  treatCount = constrain(prefs.getUChar("treats", 0), 0, TREAT_MAX);
  treatSteps = constrain(prefs.getUChar("tsteps", 0), 0, STEPS_PER_TREAT - 1);
  prefs.end();
}

void update(uint32_t now, bool awake) {
  uint32_t dt = lastUpdate ? now - lastUpdate : 0;
  lastUpdate = now;
  // Laengere Pause = das Tier war nicht zu sehen (Menue, GIF-Modus, Display aus): zaehlt nicht als wach
  if (dt > 5000) dt = 0;
  if (awake) {
    awakeMs += dt;
    while (awakeMs >= DECAY_MS) {
      awakeMs -= DECAY_MS;
      addMood(-1);
    }
  }
  if (fullness > 0 && (int32_t)(now - digestAt) >= 0) {
    --fullness;
    digestAt = now + DIGEST_MS;
  }
  if (dirty && now - lastSave >= SAVE_AFTER_MS) save();
}

int mood() {
  return moodValue;
}

Mood level() {
  if (moodValue >= HAPPY_FROM) return Mood::Happy;
  if (moodValue < BORED_BELOW) return Mood::Bored;
  return Mood::Content;
}

const char *moodText() {
  switch (level()) {
    case Mood::Happy: return "Fröhlich";
    case Mood::Bored: return "Gelangweilt";
    default: return "Zufrieden";
  }
}

int treats() {
  return treatCount;
}

int stepsToNextTreat() {
  return treatCount >= TREAT_MAX ? 0 : STEPS_PER_TREAT - treatSteps;
}

bool onUse(int steps) {
  if (steps <= 0) return false;
  moodSteps += steps;
  if (moodSteps >= USE_STEPS_PER_MOOD) {
    addMood(moodSteps / USE_STEPS_PER_MOOD);
    moodSteps %= USE_STEPS_PER_MOOD;
  }
  if (treatCount >= TREAT_MAX) return false;
  treatSteps += steps;
  dirty = true;
  if (treatSteps < STEPS_PER_TREAT) return false;
  treatSteps = 0;  // Rest verfaellt: hoechstens ein Leckerli auf einmal
  ++treatCount;
  return true;
}

void onPetted() {
  const uint32_t now = millis();
  if (now - petWindowStart >= PET_BUDGET_MS) {
    petWindowStart = now;
    petGained = 0;
  }
  const int gain = min(PET_GAIN, PET_BUDGET - petGained);
  if (gain <= 0) return;
  petGained += gain;
  addMood(gain);
}

void onEvent() {
  addMood(EVENT_GAIN);
}

FeedResult feed() {
  if (treatCount == 0) return FeedResult::NoTreats;
  if (fullness >= FULL_AT) return FeedResult::Full;
  --treatCount;
  if (fullness++ == 0) digestAt = millis() + DIGEST_MS;
  addMood(FEED_GAIN);
  dirty = true;
  if (millis() - lastSave >= 5000) save();  // Fuettern gleich sichern
  return FeedResult::Fed;
}

void toJson(JsonObject out) {
  out["pet_mood"] = moodValue;
  out["pet_mood_text"] = moodText();
  out["pet_treats"] = treatCount;
  out["pet_treat_max"] = TREAT_MAX;
}

}  // namespace petcare
