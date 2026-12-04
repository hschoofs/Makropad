#include "devconfig.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "config.h"
#include "out.h"
#include "ff.h"
#include "gifs.h"
#include "macros.h"
#include "storage.h"

namespace devconfig {

void load() {
  if (!storage::mounted()) return;
  FIL f;
  if (f_open(&f, storage::path(config::CONFIG_FILE).c_str(), FA_READ) != FR_OK) {
    out::println("Konfiguration: keine Datei, Standardwerte");
    return;
  }
  const size_t size = f_size(&f);
  String text;
  bool ok = size > 0 && size < 32 * 1024 && text.reserve(size);
  if (ok) {
    char chunk[256];
    UINT read = 0;
    while (f_read(&f, chunk, sizeof(chunk), &read) == FR_OK && read > 0) {
      text.concat(chunk, read);
    }
  }
  f_close(&f);

  JsonDocument doc;
  if (!ok || deserializeJson(doc, text) != DeserializationError::Ok) {
    out::println("Konfiguration: Datei defekt, Standardwerte");
    return;
  }
  const char *error = nullptr;
  if (doc["macros"].is<JsonArrayConst>() && !macros::fromJson(doc["macros"].as<JsonArrayConst>(), error)) {
    out::printf("Konfiguration: Makros ungueltig (%s), Standard-Makros\n", error);
  }
  gifs::setDisabled(doc["gifs"]["disabled"].as<JsonArrayConst>());
  out::printf("Konfiguration geladen: %d Makros\n", macros::count());
}

bool save() {
  // Solange der PC das Laufwerk eingebunden hat, darf nur er schreiben
  if (!storage::mounted() || storage::driveEnabled()) return false;

  JsonDocument doc;
  macros::toJson(doc["macros"].to<JsonArray>());
  gifs::disabledJson(doc["gifs"]["disabled"].to<JsonArray>());
  String text;
  serializeJsonPretty(doc, text);

  // Erst in eine Hilfsdatei schreiben, dann umbenennen: so bleibt bei Stromausfall die alte Datei erhalten
  const String target = storage::path(config::CONFIG_FILE);
  const String temp = target + ".tmp";
  FIL f;
  if (f_open(&f, temp.c_str(), FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return false;
  UINT written = 0;
  const bool ok = f_write(&f, text.c_str(), text.length(), &written) == FR_OK && written == text.length();
  f_close(&f);
  if (!ok) {
    f_unlink(temp.c_str());
    return false;
  }
  f_unlink(target.c_str());
  return f_rename(temp.c_str(), target.c_str()) == FR_OK;
}

}  // namespace devconfig
