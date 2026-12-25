#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "buttons.h"
#include "hid.h"
#include "input.h"
#include "mode.h"

// Einstellungen: Werte, Anzeige-Texte, Aenderung und dauerhafte Speicherung (NVS).
// Aenderungen wirken sofort (Helligkeit, LEDs, USB-Laufwerk ...).
namespace settings {

// Was der Bildschirmschoner zeigt
enum class SaverMotif : uint8_t { Gifs, Cat };
constexpr int SAVER_MOTIF_COUNT = 2;

// LEDs im Bildschirmschoner
enum class LedIdle : uint8_t { Off, Dim, Breathe, Circle };
constexpr int LED_IDLE_COUNT = 4;
// Grundlicht im Betrieb (LEDs dauerhaft an)
constexpr int LED_AMBIENT_COUNT = 4;  // Aus, Schwach, Mittel, Hell

struct Values {
  uint8_t brightness;   // Display-Helligkeit in Prozent (10..100)
  uint8_t ledLevel;     // LED-Helligkeit in Prozent (0 = aus .. 100)
  uint8_t saverIndex;   // Index in die Liste der Schoner-Zeiten (nur GIF-Modus)
  SaverMotif saverMotif;  // GIFs (ohne GIFs: Ringe) oder Katze
  uint8_t sleepIndex;   // Index in die Liste der Standby-Zeiten (Finn schlaeft ein)
  bool sleepDim;        // im Standby Display nur dimmen statt ausschalten (LEDs: ledIdle)
  bool scrollReverse;   // Scrollrichtung umkehren
  // --- Farben (0xRRGGBB) ---
  uint32_t modeColors[MODE_COUNT];  // Akzentfarbe je Modus (Display und LEDs)
  bool ledFixed;                    // LEDs immer in ledColor statt in der Modusfarbe
  uint32_t ledColor;
  uint32_t muteColor;               // Stumm (Display und LEDs)
  uint32_t macroColor;              // Makro-Seite und Aufblitzen beim Ausfuehren
  // --- LED-Verhalten ---
  uint8_t flashIndex;               // Dauer des Aufleuchtens (Index in die Liste)
  uint8_t ambientIndex;             // Grundlicht 0 = aus .. 3 = hell
  LedIdle ledIdle;      // LEDs im Standby (und im GIF-Schoner)
  // --- Finn ---
  char background[65];              // Datei im Ordner backgrounds/, leer = kein Hintergrund
  char pet[33];                     // Ordner in pets/, leer = eingebauter Finn
  // --- Encoder-Knopf ---
  uint8_t buttons[MODE_COUNT][buttons::PRESS_COUNT];  // Aktion je Modus und Druckart (buttons::Action)
  uint8_t petSwapIndex;             // Tiere automatisch wechseln (Index in die Liste, 0 = aus)
  // --- Externe Tasten (gleiche Belegung in allen Modi) ---
  uint8_t keys[input::KEY_COUNT][buttons::PRESS_COUNT];
  // --- System am PC: Mac-Kuerzel fuer Makros, Zoom und Mikro ---
  hid::Host host;
};

// Gespeicherte Werte laden (ohne sie anzuwenden)
void begin();
// Alle Werte anwenden; nach display::begin() und leds::begin() aufrufen
void applyAll();
const Values &get();
// GIF-Modus: Schoner startet nach so vielen ms ohne Bedienung; 0 = nie
uint32_t screensaverDelayMs();
// Standby nach so vielen ms ohne Bedienung: Finn schlaeft ein, Display gedimmt/aus, LEDs Standby-Effekt; 0 = nie
uint32_t sleepDelayMs();
// Tiere automatisch wechseln: Abstand in ms, 0 = aus
uint32_t petSwapMs();
// zum naechsten Tier wechseln (eingebauter Finn, dann die Ordner; ein Ordner-Finn zaehlt nicht doppelt).
// false, wenn es kein anderes Tier gibt.
bool nextPet();
// Display-Helligkeit im gedimmten Standby (Prozent)
uint8_t dimBrightness();
// Akzentfarbe eines Modus (Display)
uint32_t modeColor(Mode m);
// Farbe der LEDs im Modus m (feste LED-Farbe oder Modusfarbe)
uint32_t ledColor(Mode m);
// Dauer des Aufleuchtens in ms
uint16_t ledFlashMs();
// Grundlicht als Anteil 0..255 der LED-Helligkeit; 0 = aus
uint8_t ledAmbientShare();
// Aktion des Encoder-Knopfs (buttons::Action)
uint8_t buttonAction(Mode m, buttons::Press p);
// Aktion einer externen Taste (0 = Taste 1)
uint8_t keyAction(int key, buttons::Press p);
// Makros wurden neu geordnet/geloescht: newIndex[alt] = neuer Index oder -1 (Belegung zieht mit)
void remapMacros(JsonArrayConst newIndex);

// ---------- Geraetemenue ----------
// Die Einstellungen sind in Gruppen geordnet (Ring der Gruppen -> Liste der Eintraege -> Wert aendern).
int groupCount();
const char *groupName(int group);
const char *groupSymbol(int group);   // LVGL-Symbol (Ersatz, falls das Bild fehlt)
const char *groupIcon(int group);     // Pixel-Art-Symbol (Name in icons.h)
// Eintraege einer Gruppe; ausgeblendet sind die, die gerade nichts bewirken (z. B. Hintergrund bei GIFs)
int groupSize(int group);
int groupItem(int group, int index);  // Eintrag (fuer name(), valueText() ...), -1 wenn ungueltig
// Modus, aus dem das Menue geoeffnet wurde (die Knopf-Belegung gilt fuer ihn)
void setMenuMode(Mode m);

int count();
const char *name(int item);
const char *symbol(int item);
const char *icon(int item);  // Pixel-Art-Symbol (Name in icons.h)
// Schalter (Klick schaltet direkt um) oder Wert (Klick -> bearbeiten, drehen -> aendern)
bool isToggle(int item);
// Nur Anzeige (z. B. Geraeteinfo): Klick tut nichts
bool isReadOnly(int item);
// Stufenloser Wert in 1-%-Schritten (Drehen wird beim schnellen Drehen beschleunigt)
bool isContinuous(int item);
String valueText(int item);
// true, wenn der Wert "an" bzw. aktiv ist (fuer die Farbe)
bool isOn(int item);
// Fuellstand fuer den Ring 0..100, -1 = keinen Ring zeigen
int valuePercent(int item);
// Zusatzzeile unter dem Wert (z. B. Speicherplatz); leer = keine
String detailText(int item);
// Zusatzzeile auch in der Liste zeigen (Schalter, Anzeigen, Knopf-Belegung: "im Modus ...")
bool detailInList(int item);
// Eigene Farbe fuer Wert und Ring (z. B. LED-Farbe), -1 = Standardfarben
int32_t valueColor(int item, Mode current);

void toggle(int item);
void adjust(int item, int delta);
// Geaenderte Werte dauerhaft speichern
void save();

// ---------- Austausch mit der PC-App ----------
// Werte + Auswahllisten (Zeiten in Sekunden, 0 = aus)
void toJson(JsonObject out);
// Nur die enthaltenen Werte aendern, anwenden und speichern; Zeiten werden auf die naechste Stufe gerundet.
// Farben: Zahlen 0xRRGGBB
void fromJson(JsonObjectConst in);

}  // namespace settings
