#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include <stdint.h>

// Hintergruende fuer Finn: GIFs (80x80, Pixel-Art) im Ordner config::BACKGROUND_DIR auf dem Laufwerk.
// Der gewaehlte Hintergrund wird erst geladen, wenn er gebraucht wird (update()), und Bild fuer Bild entpackt.
// Finns Position steht als Kommentar im GIF ("finn_x=12 finn_y=8", logische Pixel), sonst mittig.
namespace background {

constexpr int SIZE = 80;          // Kantenlaenge (logische Pixel; auf dem Display 3-fach)
constexpr int FINN_DEFAULT = 8;   // Finn (64x64) mittig

// Dateiliste (neu) einlesen und den Ordner anlegen, falls er fehlt; danach wird neu geladen
void scan();
int count();
const char *fileName(int index);  // Dateiname ohne Pfad

// Hintergrund waehlen (Dateiname, "" = keiner); wird beim naechsten update() geladen
void select(const char *name);

// Regelmaessig aufrufen, solange Finn sichtbar ist: laedt bei Bedarf und schaltet die Animation weiter.
// true, wenn sich das Bild geaendert hat (neues Bild, geladen oder entfernt)
bool update(uint32_t now);

// true, wenn ein Hintergrund geladen ist
bool active();
// SIZE x SIZE Pixel im LVGL-Farbformat (RGB565, wie lv_color_t::full); nur gueltig, wenn active()
const uint16_t *pixels();
// Finns linke obere Ecke im Hintergrund (logische Pixel)
int finnX();
int finnY();

// true, wenn der Dateiname als Hintergrund taugt (keine Pfade, Endung .gif)
bool validName(const char *name);
// [Dateiname, ...]
void listJson(JsonArray out);

}  // namespace background
