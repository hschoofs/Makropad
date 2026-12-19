#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

// Pflege des Haustiers: Laune und Leckerlis (ein gemeinsamer Stand fuer alle Tiere, im NVS gespeichert).
// Sanft: das Tier wird nie richtig traurig (Laune hoechstens bis MOOD_MIN), es gibt keinen Hunger.
//   - Laune sinkt langsam, solange das Tier wach ist; steigt durch Streicheln, Fuettern und Benutzung
//   - Leckerlis verdient man durch Benutzung (Drehen, Knopf-Aktionen), gefuettert wird per Langdruck
//   - nach mehreren Leckerlis kurz hintereinander ist es satt und lehnt ab
namespace petcare {

constexpr int MOOD_MIN = 20;
constexpr int MOOD_MAX = 100;
constexpr int TREAT_MAX = 10;
constexpr int STEPS_PER_TREAT = 100;  // Drehschritte; eine Knopf-Aktion zaehlt ACTION_STEPS
constexpr int ACTION_STEPS = 10;

enum class Mood : uint8_t { Bored, Content, Happy };
enum class FeedResult : uint8_t { Fed, NoTreats, Full };

// Gespeicherten Stand laden
void begin();
// Regelmaessig aufrufen, solange das Tier zu sehen ist (awake: nicht im Standby). Speichert verzoegert.
void update(uint32_t now, bool awake);

int mood();  // MOOD_MIN..MOOD_MAX
Mood level();
const char *moodText();  // "Fröhlich", "Zufrieden", "Gelangweilt"
int treats();
int stepsToNextTreat();

// Benutzung (Drehschritte bzw. ACTION_STEPS je Aktion); true, wenn dabei ein Leckerli verdient wurde
bool onUse(int steps);
void onPetted();
// Abwechslung (Besucher, Fundstueck): etwas bessere Laune
void onEvent();
FeedResult feed();

// Nur lesend fuer die App: pet_mood (Prozent), pet_mood_text, pet_treats, pet_treat_max
void toJson(JsonObject out);

}  // namespace petcare
