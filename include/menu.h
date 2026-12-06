#pragma once

#include <lvgl.h>

#include "mode.h"

// Geraetemenue in drei Ebenen:
//   Ring   - Gruppen (Display, Startbildschirm, LEDs, Bedienung, System) + Schliessen im Kreis
//   Liste  - die Einstellungen einer Gruppe; Schalter wechseln direkt, am Ende "Zurueck"
//   Wert   - eine Einstellung bearbeiten (Ring zeigt den Wert, Drehen aendert, Klick bestaetigt)
// Die Inhalte kommen aus settings (Gruppen und Eintraege).
namespace menu {

enum class Result : uint8_t { None, Close };  // Close: Menue soll geschlossen werden

void build(lv_obj_t *screen);
// Anzeigen (beginnt im Ring bei der zuletzt gewaehlten Gruppe) / verbergen (Aenderungen speichern)
void show(Mode current);
void hide();
// Neu zeichnen, z. B. weil sich ein Wert von selbst geaendert hat (USB-Laufwerk)
void refresh();

void rotate(int delta, int accel);  // Auswahl wechseln bzw. Wert aendern (accel: Beschleunigung)
Result click();                      // oeffnen, umschalten, bearbeiten, bestaetigen
Result back();                       // eine Ebene zurueck; im Ring: schliessen
Result tap(int x, int y);            // Tippen: im Ring auf eine Gruppe, sonst wie click()

}  // namespace menu
