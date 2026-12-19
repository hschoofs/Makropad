#pragma once

#include <stddef.h>
#include <stdint.h>

// Firmware-Update ueber die App (siehe PLAN.md, "Firmware-Update ueber die App").
// Die neue Firmware landet im freien OTA-Platz; die laufende bleibt unangetastet. Erst wenn das ganze Image
// angekommen und geprueft ist, wird der Platz zum Starten vorgemerkt und neu gestartet.
// Eine neue Version laeuft zuerst "auf Probe": erst nach VALID_AFTER_MS ohne Absturz gilt sie als gut.
// Stuerzt sie vorher ab, startet der Bootloader beim naechsten Mal wieder die alte (App-Rollback).
namespace ota {

// In setup(): meldet, ob die laufende Firmware auf Probe laeuft bzw. ob zuletzt eine verworfen wurde
void begin();
// In loop(): Probezeit beenden, nach erfolgreichem Update neu starten
void update();

// Uebertragung; Rueckgabe nullptr = ok, sonst Fehlercode fuer das Protokoll
const char *start(uint32_t size);
const char *write(const uint8_t *data, size_t length);
const char *finish();  // prueft das Image, merkt es zum Starten vor, Neustart kurz darauf
void abort();

bool active();
uint32_t received();
uint32_t size();

// Infos fuer die App
uint32_t slotSize();          // Platz fuer eine Firmware (Bytes)
const char *runningSlot();    // "ota_0" / "ota_1"
bool rolledBack();            // eine neue Version ist abgestuerzt, die alte laeuft wieder
bool pending();               // laufende Version ist noch auf Probe

}  // namespace ota
