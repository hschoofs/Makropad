#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

// Einstellungen: Werte, Anzeige-Texte, Aenderung und dauerhafte Speicherung (NVS).
// Aenderungen wirken sofort (Helligkeit, LEDs, USB-Laufwerk ...).
namespace settings {

struct Values {
  uint8_t brightness;   // Display-Helligkeit in Prozent (10..100)
  uint8_t ledLevel;     // LED-Helligkeit in Prozent (0 = aus .. 100)
  uint8_t saverIndex;   // Index in die Liste der Bildschirmschoner-Zeiten
  uint8_t sleepIndex;   // Index in die Liste der Ruhezustand-Zeiten
  bool scrollReverse;   // Scrollrichtung umkehren
};

// Gespeicherte Werte laden (ohne sie anzuwenden)
void begin();
// Alle Werte anwenden; nach display::begin() und leds::begin() aufrufen
void applyAll();
const Values &get();
// Bildschirmschoner-Verzoegerung in ms; 0 = nie
uint32_t screensaverDelayMs();
// Ruhezustand (Display aus) nach so vielen ms ohne Bedienung; 0 = nie
uint32_t sleepDelayMs();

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

void toggle(int item);
void adjust(int item, int delta);
// Geaenderte Werte dauerhaft speichern
void save();

// ---------- Austausch mit der PC-App ----------
// Werte + Auswahllisten (Zeiten in Sekunden, 0 = aus)
void toJson(JsonObject out);
// Nur die enthaltenen Werte aendern, anwenden und speichern; Zeiten werden auf die naechste Stufe gerundet
void fromJson(JsonObjectConst in);

}  // namespace settings
