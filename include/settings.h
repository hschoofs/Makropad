#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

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
  uint8_t saverIndex;   // Index in die Liste der Bildschirmschoner-Zeiten
  SaverMotif saverMotif;  // GIFs (ohne GIFs: Ringe) oder Katze
  uint8_t sleepIndex;   // Index in die Liste der Ruhezustand-Zeiten
  bool sleepDim;        // im Ruhezustand Display nur dimmen statt ausschalten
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
  LedIdle ledIdle;
  // --- Finn ---
  char background[65];              // Datei im Ordner backgrounds/, leer = kein Hintergrund
};

// Gespeicherte Werte laden (ohne sie anzuwenden)
void begin();
// Alle Werte anwenden; nach display::begin() und leds::begin() aufrufen
void applyAll();
const Values &get();
// Bildschirmschoner-Verzoegerung in ms; 0 = nie
uint32_t screensaverDelayMs();
// Ruhezustand (Display aus bzw. gedimmt) nach so vielen ms ohne Bedienung; 0 = nie
uint32_t sleepDelayMs();
// Display-Helligkeit im gedimmten Ruhezustand (Prozent)
uint8_t dimBrightness();
// Akzentfarbe eines Modus (Display)
uint32_t modeColor(Mode m);
// Farbe der LEDs im Modus m (feste LED-Farbe oder Modusfarbe)
uint32_t ledColor(Mode m);
// Dauer des Aufleuchtens in ms
uint16_t ledFlashMs();
// Grundlicht als Anteil 0..255 der LED-Helligkeit; 0 = aus
uint8_t ledAmbientShare();

// ---------- Einstellungsseite ----------
int count();
const char *name(int item);
const char *symbol(int item);
// Schalter (Klick schaltet direkt um) oder Wert (Klick -> bearbeiten, drehen -> aendern)
bool isToggle(int item);
// Stufenloser Wert in 1-%-Schritten (Drehen wird beim schnellen Drehen beschleunigt)
bool isContinuous(int item);
String valueText(int item);
// true, wenn der Wert "an" bzw. aktiv ist (fuer die Farbe)
bool isOn(int item);
// Fuellstand fuer den Ring 0..100, -1 = keinen Ring zeigen
int valuePercent(int item);
// Zusatzzeile unter dem Wert (z. B. Speicherplatz); leer = keine
String detailText(int item);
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
