#pragma once

#include <lvgl.h>

// Haustier (Katze) als dauerhafter Startbildschirm (Schoner-Motiv "Katze").
// Die Katze bleibt beim Bedienen sichtbar: Drehen, Klicken usw. zeigen nur eine kleine Info oben
// und die Katze reagiert darauf. Tippen streichelt sie.
namespace pet {


enum class Reaction : uint8_t {
  Happy,     // lauter
  Annoyed,   // leiser
  LookUp,    // hoch scrollen
  LookDown,  // runter scrollen
  Zoom,      // Lupe
  Mute,      // haelt sich die Ohren zu
  Jump,      // sonstige Aktionen, Moduswechsel
};

// Ebene anlegen (versteckt); false, wenn kein Speicher fuer das Bild frei ist
bool begin(lv_obj_t *screen);
bool available();
void show();  // sichtbar machen, Katze wach und sitzend
void hide();
// Regelmaessig aufrufen, solange sichtbar (Animation)
void update();
// Statt update(), solange das Display im Standby ganz aus ist: zeichnet nichts, wechselt aber das Tier
// (Einstellung "Tier wechseln") und laedt es, damit beim Aufwachen das neue Tier aufwacht
void sleepTick();

// Kleine Info oben (blendet nach kurzer Zeit aus)
void info(const char *symbol, const char *text, lv_color_t color);
// Modus-Punkte unten
void setDots(int active, lv_color_t color);

void react(Reaction r);
// Drehen in jedem Modus: Feder einen Schritt hoch (-1) oder runter (+1); das Tier folgt ihr
void playToy(int dir);
// Drehen (Vorzeichen = Richtung): Wollknaeuel rollt mit; schnelles Hin und Her macht schwindelig
void turn(int steps);
// Bedienung ohne eigene Reaktion: weckt die Katze bzw. haelt sie wach
void poke();
// Streicheln (Tippen)
void stroke();
// Fuettern (Display lang druecken): frisst ein Leckerli, ist satt oder es gibt keins (siehe petcare.h)
void feed();
// Farbe, in der die LEDs beim Streicheln aufleuchten (je Tier, pet.json)
uint32_t ledColor();

}  // namespace pet
