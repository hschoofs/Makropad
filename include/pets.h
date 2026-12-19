#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <stdint.h>

// Haustiere: Aussehen des Tiers auf dem Startbildschirm. Das Verhalten steht in pet.cpp und fordert
// Animationen mit fester Bedeutung an; das gewaehlte Tier liefert die Bilder dazu.
//
// Eingebaut ist Finn (immer verfuegbar). Weitere Tiere liegen auf dem Laufwerk im Ordner
// config::PET_DIR, ein Unterordner pro Tier:
//   <ordner>/pet.json     Name und Aussehen, z. B.
//                         {"name": "Tiger", "head": [32, 34], "sleep_head": [30, 44], "shadow": [32, 62, 22],
//                          "pet_color": "FF6FA8", "treat": "fish", "timing": {"happy": 120}}
//   <ordner>/<anim>.gif   eine Animation pro Datei (Namen siehe ANIM_NAMES), 64x64 Pixel,
//                         Bild 0 = Grundhaltung; bei "idle" ist Bild 1 das Blinzeln
// Fehlt eine Animation, springt ein Ersatz ein (siehe fallback()). Das gewaehlte Tier wird beim Wechsel
// einmal komplett in den PSRAM entpackt: gleiches Format wie der eingebaute Finn, gleich fluessig.
namespace pets {

constexpr int SIZE = 64;  // Kantenlaenge eines Bilds (logische Pixel)

// Feste Bedeutungen; die ersten REQUIRED_COUNT muss jedes Tier haben
enum Anim : uint8_t {
  IDLE, HAPPY, ANNOYED, LOOK, MUTE, HOP, PETTED, LIE_DOWN, SLEEP,  // Pflicht
  ZOOM, DIZZY, YAWN,                                              // vorhanden bei Finn
  EAT, GROOM, STRETCH, SNEEZE, WALK, PLAY, TRICK, BORED, STARTLE,  // Stimmung, Ereignisse
  SWAT,  // tatzt nach der Feder (Scrollen)
  ANIM_COUNT
};
constexpr int REQUIRED_COUNT = SLEEP + 1;
extern const char *const ANIM_NAMES[ANIM_COUNT];  // Dateinamen ohne ".gif"

// Bilder einer Animation (Indizes fuer frame())
struct Clip {
  uint8_t count;
  const uint16_t *frames;
  uint16_t stepMs;  // eigener Takt aus pet.json, 0 = Takt der Firmware
};

// Ordner auf dem Laufwerk (neu) einlesen und den Ordner anlegen, falls er fehlt
void scan();
int count();                  // Tiere auf dem Laufwerk (ohne den eingebauten Finn)
const char *folder(int index);
const char *name(int index);  // Name aus pet.json (sonst der Ordnername)

// Tier waehlen: Ordnername, "" = eingebauter Finn. Wird beim naechsten update() geladen.
void select(const char *folder);
// Regelmaessig aufrufen, solange das Tier sichtbar ist; laedt bei Bedarf. true, wenn sich das Tier geaendert hat.
bool update();
// Aendert sich bei jedem Wechsel (dann Farben und Bild neu berechnen)
uint32_t revision();

// ---------- Das aktuelle Tier ----------
const char *currentName();
bool has(Anim a);           // eigene Animation (ohne Ersatz)
const Clip &clip(Anim a);   // mit Ersatz, falls sie fehlt
const uint8_t *frame(uint16_t index);  // SIZE x SIZE Paletten-Indizes, 0 = durchsichtig
int paletteSize();
uint32_t paletteColor(int index);  // 0xRRGGBB
// Anker fuer Effekte und Schatten (Pixel im Bild)
// Ankerpunkte schon in Display-Richtung (bei gespiegelten Tieren gespiegelt)
bool mirrored();     // Bilder beim Zeichnen waagerecht spiegeln
int headX();         // Herzen und Sterne ueber dem Kopf
int headY();
int sleepHeadX();    // dort steigen im Schlaf die "Z" auf
int sleepHeadY();
int shadowX();       // Mitte des Schattens unter den Pfoten
int shadowY();
int shadowRadius();  // halbe Breite
uint32_t petColor();  // LED-Farbe beim Streicheln
bool treatIsBone();   // Leckerli: Knochen statt Fisch (pet.json "treat": "bone")

// [{"id": "", "name": "Finn"}, {"id": "tiger", "name": "Tiger"}, ...]
void listJson(JsonArray out);
// true, wenn der Name als Ordnername taugt (keine Pfade)
bool validFolder(const char *folder);

}  // namespace pets
