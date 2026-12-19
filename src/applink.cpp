#include "applink.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <mbedtls/base64.h>

#include <vector>

#include "config.h"
#include "out.h"
#include "background.h"
#include "devconfig.h"
#include "ff.h"
#include "gifs.h"
#include "leds.h"
#include "macros.h"
#include "ota.h"
#include "pets.h"
#include "settings.h"
#include "storage.h"
#include "ui.h"

namespace {

constexpr size_t RX_BUFFER = 16384;    // muss mindestens eine ganze Upload-Zeile fassen
constexpr size_t LINE_LIMIT = 8192;      // laengere Zeilen werden verworfen
constexpr size_t CHUNK_MAX = 4096;     // Nutzdaten pro upload_chunk / read (vor Base64)
constexpr uint32_t FREE_MARGIN = 16 * 1024;  // Reserve auf dem Speicher fuer FAT-Verwaltung

String line;
bool lineTooLong = false;
bool infoRequested = false;
bool connected = false;
uint32_t lastMessageAt = 0;

// ---------- Upload ----------
struct Upload {
  bool active = false;
  FIL file;
  String name;
  String target;  // FatFs-Pfad der fertigen Datei
  bool isGif = false;  // im Hauptordner: danach GIF-Liste neu einlesen
  uint32_t size = 0;
  uint32_t received = 0;
  uint32_t startedAt = 0;
  uint32_t flashUs = 0;    // Zeit in f_write (zur Messung)
  uint32_t processUs = 0;  // Zeit fuer Auswerten + Schreiben + Antworten (zur Messung)
} upload;

String uploadTempPath() {
  return storage::path("/upload.tmp");
}

// ---------- Ordner ----------
// Dateibefehle (upload_begin, read, delete, list) arbeiten in einem Ordner ("dir"):
//   ""              Hauptordner (GIFs fuer den Bildschirmschoner)
//   "backgrounds"   Hintergruende
//   "pets"          Tier-Ordner (nur list)
//   "pets/<Ordner>" ein Tier (pet.json + Animationen)
enum class Area : uint8_t { Gifs, Backgrounds, Pets, Pet };

struct Place {
  Area area;
  String rel;  // Pfad auf dem Laufwerk ohne abschliessenden '/', "" = Hauptordner
};

constexpr uint32_t PET_JSON_MAX_BYTES = 16 * 1024;

const char *resolveDir(JsonObjectConst req, Place &place) {
  const String dir = req["dir"] | "";
  const String petsPrefix = String(config::PET_DIR + 1) + "/";  // "pets/"
  if (dir.isEmpty()) {
    place = {Area::Gifs, ""};
  } else if (dir == config::BACKGROUND_DIR + 1) {
    place = {Area::Backgrounds, config::BACKGROUND_DIR};
  } else if (dir == config::PET_DIR + 1) {
    place = {Area::Pets, config::PET_DIR};
  } else if (dir.startsWith(petsPrefix) && pets::validFolder(dir.c_str() + petsPrefix.length())) {
    place = {Area::Pet, String(config::PET_DIR) + "/" + (dir.c_str() + petsPrefix.length())};
  } else {
    return "bad_dir";
  }
  return nullptr;
}

String filePath(const Place &place, const char *name) {
  const String rel = place.rel + "/" + name;
  return storage::path(rel.c_str());
}

bool validFileName(const Place &place, const char *name) {
  switch (place.area) {
    case Area::Gifs:
    case Area::Backgrounds: return gifs::validName(name);
    case Area::Pet: return gifs::validName(name) || strcmp(name, "pet.json") == 0;
    default: return false;
  }
}

uint32_t maxFileBytes(const Place &place, const char *name) {
  switch (place.area) {
    case Area::Backgrounds: return config::BACKGROUND_MAX_BYTES;
    case Area::Pet: return strcmp(name, "pet.json") == 0 ? PET_JSON_MAX_BYTES : config::PET_GIF_MAX_BYTES;
    default: return config::GIF_MAX_BYTES;
  }
}

// Ordner (und darueberliegende) anlegen, falls sie fehlen
bool makeDirs(const Place &place) {
  int from = 1;
  while (from > 0) {
    const int slash = place.rel.indexOf('/', from);
    const String part = slash < 0 ? place.rel : place.rel.substring(0, slash);
    if (!part.isEmpty()) {
      const FRESULT r = f_mkdir(storage::path(part.c_str()).c_str());
      if (r != FR_OK && r != FR_EXIST) return false;
    }
    from = slash < 0 ? -1 : slash + 1;
  }
  return true;
}

// Nach Aenderungen an Hintergruenden oder Tieren neu einlesen
void placeChanged(const Place &place) {
  if (place.area == Area::Backgrounds) background::scan();
  if (place.area == Area::Pet || place.area == Area::Pets) pets::scan();
}

void abortUpload() {
  if (!upload.active) return;
  f_close(&upload.file);
  f_unlink(uploadTempPath().c_str());
  upload.active = false;
  storage::holdTrim(false);
}

// Nach Aenderungen an den GIF-Dateien: Liste neu einlesen, Bildschirmschoner neu starten
void gifsChanged() {
  gifs::scan();
  ui::reloadScreensaver();
}

// ---------- Befehle ----------
// Jeder Befehl fuellt 'res' und gibt nullptr (Erfolg) oder einen Fehlercode zurueck.
using Handler = const char *(*)(JsonObjectConst req, JsonObject res);

const char *cmdInfo(JsonObjectConst, JsonObject res) {
  res["name"] = "Makropad";
  res["firmware"] = config::FIRMWARE_VERSION;
  res["protocol"] = config::PROTOCOL_VERSION;
  res["storage_total_kb"] = storage::totalKB();
  res["storage_free_kb"] = storage::freeKB();
  res["gifs"] = gifs::count();
  res["macros_max"] = config::MACRO_MAX;
  res["gif_max_bytes"] = config::GIF_MAX_BYTES;
  res["chunk_max"] = CHUNK_MAX;
  res["folders"] = true;  // Dateibefehle mit "dir" (Hintergruende, Tiere), list / delete_dir / rescan
  // Firmware-Update ueber die App (fehlt bei aelterer Firmware bzw. ist 0 bei alter Partitionstabelle)
  res["firmware_max_bytes"] = ota::slotSize();
  res["firmware_slot"] = ota::runningSlot();
  res["firmware_pending"] = ota::pending();
  res["firmware_rolled_back"] = ota::rolledBack();
  return nullptr;
}

const char *cmdPing(JsonObjectConst, JsonObject) {
  return nullptr;
}

const char *cmdGetSettings(JsonObjectConst, JsonObject res) {
  settings::toJson(res["settings"].to<JsonObject>());
  return nullptr;
}

const char *cmdSetSettings(JsonObjectConst req, JsonObject res) {
  if (!req["settings"].is<JsonObjectConst>()) return "bad_request";
  settings::fromJson(req["settings"].as<JsonObjectConst>());
  ui::wake();  // Helligkeit sichtbar machen, auch aus dem Ruhezustand
  settings::toJson(res["settings"].to<JsonObject>());
  return nullptr;
}

const char *cmdGetMacros(JsonObjectConst, JsonObject res) {
  macros::toJson(res["macros"].to<JsonArray>());
  macros::symbolNames(res["symbols"].to<JsonArray>());
  return nullptr;
}

const char *cmdSetMacros(JsonObjectConst req, JsonObject) {
  const char *error = "bad_request";
  if (!req["macros"].is<JsonArrayConst>() || !macros::fromJson(req["macros"].as<JsonArrayConst>(), error)) {
    return error;
  }
  // Umsortiert/geloescht: Knopf-Belegung zieht mit (remap[alter Index] = neuer Index oder -1)
  if (req["remap"].is<JsonArrayConst>()) settings::remapMacros(req["remap"].as<JsonArrayConst>());
  ui::reloadMacros();
  return devconfig::save() ? nullptr : "save_failed";
}

const char *cmdRunMacro(JsonObjectConst req, JsonObject) {
  const int index = req["index"] | -1;
  if (index < 0 || index >= macros::count()) return "bad_index";
  macros::run(index);
  leds::onColor(settings::get().macroColor);
  return nullptr;
}

const char *cmdListGifs(JsonObjectConst, JsonObject res) {
  gifs::listJson(res["gifs"].to<JsonArray>());
  res["storage_free_kb"] = storage::freeKB();
  return nullptr;
}

const char *cmdSetGif(JsonObjectConst req, JsonObject) {
  const char *name = req["name"] | "";
  if (!req["enabled"].is<bool>()) return "bad_request";
  if (!gifs::setEnabled(name, req["enabled"].as<bool>())) return "not_found";
  ui::reloadScreensaver();
  return devconfig::save() ? nullptr : "save_failed";
}

const char *cmdDelete(JsonObjectConst req, JsonObject) {
  Place place{Area::Gifs, ""};
  if (const char *error = resolveDir(req, place)) return error;
  const char *name = req["name"] | "";
  if (!validFileName(place, name)) return "bad_name";
  if (f_unlink(filePath(place, name).c_str()) != FR_OK) return "not_found";
  if (place.area == Area::Gifs) {
    gifsChanged();
    devconfig::save();  // Eintrag in der Liste der deaktivierten GIFs darf bleiben, schadet nicht
  } else {
    placeChanged(place);
  }
  return nullptr;
}

// Ein Tier komplett loeschen: alle Dateien im Ordner, dann den Ordner
const char *cmdDeleteDir(JsonObjectConst req, JsonObject) {
  Place place{Area::Gifs, ""};
  if (const char *error = resolveDir(req, place)) return error;
  if (place.area != Area::Pet) return "bad_dir";
  const String dir = storage::path(place.rel.c_str());
  FF_DIR d;
  if (f_opendir(&d, dir.c_str()) != FR_OK) return "not_found";
  std::vector<String> names;
  FILINFO info;
  bool hasSubdir = false;
  while (f_readdir(&d, &info) == FR_OK && info.fname[0] != '\0') {
    if (info.fattrib & AM_DIR) {
      hasSubdir = true;
      continue;
    }
    names.push_back(info.fname);
  }
  f_closedir(&d);
  if (hasSubdir) return "not_empty";  // nur flache Tier-Ordner loeschen
  for (const String &n : names) {
    if (f_unlink((dir + "/" + n).c_str()) != FR_OK) return "io_error";
  }
  if (f_unlink(dir.c_str()) != FR_OK) return "io_error";
  out::printf("[%7lu] Tier geloescht: %s (%d Dateien)\n", millis(), place.rel.c_str(), (int)names.size());
  placeChanged(place);
  return nullptr;
}

// Dateien und Unterordner eines Ordners: [{"name", "size", "dir"}]
const char *cmdList(JsonObjectConst req, JsonObject res) {
  Place place{Area::Gifs, ""};
  if (const char *error = resolveDir(req, place)) return error;
  JsonArray files = res["files"].to<JsonArray>();
  FF_DIR d;
  const String dir = place.rel.isEmpty() ? storage::path("/") : storage::path(place.rel.c_str());
  if (f_opendir(&d, dir.c_str()) == FR_OK) {
    FILINFO info;
    while (f_readdir(&d, &info) == FR_OK && info.fname[0] != '\0') {
      if (info.fattrib & (AM_HID | AM_SYS)) continue;
      JsonObject f = files.add<JsonObject>();
      f["name"] = (const char *)info.fname;
      f["size"] = (uint32_t)info.fsize;
      f["dir"] = (info.fattrib & AM_DIR) != 0;
    }
    f_closedir(&d);
  }
  res["storage_free_kb"] = storage::freeKB();
  return nullptr;
}

// Nach mehreren Uploads (z. B. einem ganzen Tier): alles neu einlesen, wie nach Aenderungen am Laufwerk
const char *cmdRescan(JsonObjectConst, JsonObject) {
  gifs::scan();
  background::scan();
  pets::scan();
  ui::reloadScreensaver();
  return nullptr;
}

const char *cmdUploadBegin(JsonObjectConst req, JsonObject) {
  abortUpload();
  Place place{Area::Gifs, ""};
  if (const char *error = resolveDir(req, place)) return error;
  const char *name = req["name"] | "";
  const uint32_t size = req["size"] | 0;
  if (!validFileName(place, name)) return "bad_name";
  if (size == 0 || size > maxFileBytes(place, name)) return "bad_size";
  const String target = filePath(place, name);

  // Eine gleichnamige Datei wird am Ende ersetzt: ihr Platz zaehlt als frei
  uint64_t available = (uint64_t)storage::freeKB() * 1024;
  FILINFO existing;
  if (f_stat(target.c_str(), &existing) == FR_OK) available += existing.fsize;
  if (available < (uint64_t)size + FREE_MARGIN) return "no_space";
  if (!makeDirs(place)) return "io_error";

  if (f_open(&upload.file, uploadTempPath().c_str(), FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return "io_error";
  upload.active = true;
  storage::holdTrim(true);
  upload.name = name;
  upload.target = target;
  upload.isGif = place.area == Area::Gifs;
  upload.size = size;
  upload.received = 0;
  upload.startedAt = millis();
  upload.flashUs = 0;
  upload.processUs = 0;
  ui::onTransfer(0);  // stoppt auch den Bildschirmschoner (GIF-Wiedergabe kostet viel Rechenzeit)
  return nullptr;
}

const char *cmdUploadChunk(JsonObjectConst req, JsonObject res) {
  if (!upload.active) return "no_upload";
  const char *data = req["data"] | "";
  static uint8_t decoded[CHUNK_MAX];
  size_t length = 0;
  if (mbedtls_base64_decode(decoded, sizeof(decoded), &length, (const uint8_t *)data, strlen(data)) != 0) {
    abortUpload();
    return "bad_data";
  }
  if (upload.received + length > upload.size) {
    abortUpload();
    return "bad_size";
  }
  UINT written = 0;
  const uint32_t t0 = micros();
  const FRESULT result = f_write(&upload.file, decoded, length, &written);
  upload.flashUs += micros() - t0;
  if (result != FR_OK || written != length) {
    abortUpload();
    return "io_error";
  }
  upload.received += length;
  res["received"] = upload.received;
  ui::onTransfer((uint64_t)upload.received * 100 / upload.size);
  return nullptr;
}

const char *cmdUploadEnd(JsonObjectConst, JsonObject) {
  if (!upload.active) return "no_upload";
  if (upload.received != upload.size) {
    abortUpload();
    return "incomplete";
  }
  const bool closed = f_close(&upload.file) == FR_OK;
  upload.active = false;
  storage::holdTrim(false);
  const String &target = upload.target;
  f_unlink(target.c_str());
  if (!closed || f_rename(uploadTempPath().c_str(), target.c_str()) != FR_OK) {
    f_unlink(uploadTempPath().c_str());
    return "io_error";
  }
  const uint32_t ms = max<uint32_t>(1, millis() - upload.startedAt);
  out::printf("[%7lu] Hochgeladen: %s (%lu KB in %lu ms, Verarbeitung %lu ms, davon Flash %lu ms)\n",
                millis(), target.c_str(), (unsigned long)(upload.size / 1024), (unsigned long)ms,
                (unsigned long)(upload.processUs / 1000), (unsigned long)(upload.flashUs / 1000));
  // GIFs sofort neu einlesen; Hintergruende und Tiere erst mit "rescan" (ein Tier sind viele Dateien)
  if (upload.isGif) gifsChanged();
  return nullptr;
}

const char *cmdRead(JsonObjectConst req, JsonObject res) {
  Place place{Area::Gifs, ""};
  if (const char *error = resolveDir(req, place)) return error;
  const char *name = req["name"] | "";
  const uint32_t offset = req["offset"] | 0;
  const uint32_t length = min<uint32_t>(req["length"] | CHUNK_MAX, CHUNK_MAX);
  if (!validFileName(place, name)) return "bad_name";

  FIL f;
  if (f_open(&f, filePath(place, name).c_str(), FA_READ) != FR_OK) return "not_found";
  static uint8_t buffer[CHUNK_MAX];
  static unsigned char encoded[CHUNK_MAX * 4 / 3 + 8];
  UINT read = 0;
  const uint32_t size = f_size(&f);
  const bool ok = f_lseek(&f, offset) == FR_OK && f_read(&f, buffer, length, &read) == FR_OK;
  f_close(&f);
  if (!ok) return "io_error";

  size_t encodedLength = 0;
  mbedtls_base64_encode(encoded, sizeof(encoded), &encodedLength, buffer, read);
  res["size"] = size;
  res["offset"] = offset;
  res["data"] = (const char *)encoded;  // mbedtls schliesst mit '\0' ab
  return nullptr;
}

// ---------- Firmware-Update ----------
const char *cmdFwBegin(JsonObjectConst req, JsonObject res) {
  abortUpload();
  const char *error = ota::start(req["size"] | 0);
  if (error) return error;
  ui::onUpdate(0);
  res["max_bytes"] = ota::slotSize();
  return nullptr;
}

const char *cmdFwChunk(JsonObjectConst req, JsonObject res) {
  if (!ota::active()) return "no_upload";
  const char *data = req["data"] | "";
  static uint8_t decoded[CHUNK_MAX];
  size_t length = 0;
  if (mbedtls_base64_decode(decoded, sizeof(decoded), &length, (const uint8_t *)data, strlen(data)) != 0) {
    ota::abort();
    return "bad_data";
  }
  const char *error = ota::write(decoded, length);
  if (error) return error;
  res["received"] = ota::received();
  ui::onUpdate((uint64_t)ota::received() * 100 / ota::size());
  return nullptr;
}

const char *cmdFwEnd(JsonObjectConst, JsonObject) {
  const char *error = ota::finish();
  if (error) {
    ui::wake();
    return error;
  }
  ui::onUpdate(-1);  // "Neustart"; ota::update() startet kurz nach der Antwort neu
  return nullptr;
}

struct Command {
  const char *name;
  Handler handler;
  bool needsStorage;  // Dateizugriff: nur bei geschlossenem USB-Laufwerk
};

const Command COMMANDS[] = {
    {"info", cmdInfo, false},
    {"ping", cmdPing, false},
    {"get_settings", cmdGetSettings, false},
    {"set_settings", cmdSetSettings, false},
    {"get_macros", cmdGetMacros, false},
    {"set_macros", cmdSetMacros, true},
    {"run_macro", cmdRunMacro, false},
    {"list_gifs", cmdListGifs, true},
    {"set_gif", cmdSetGif, true},
    {"delete", cmdDelete, true},
    {"upload_begin", cmdUploadBegin, true},
    {"upload_chunk", cmdUploadChunk, true},
    {"upload_end", cmdUploadEnd, true},
    {"read", cmdRead, true},
    {"list", cmdList, true},
    {"delete_dir", cmdDeleteDir, true},
    {"rescan", cmdRescan, true},
    {"fw_begin", cmdFwBegin, false},
    {"fw_chunk", cmdFwChunk, false},
    {"fw_end", cmdFwEnd, false},
};

void onConnect() {
  connected = true;
  // App und PC-Laufwerk duerfen nicht gleichzeitig schreiben
  storage::setDriveEnabled(false);
  out::printf("[%7lu] App verbunden\n", millis());
}

void onDisconnect() {
  connected = false;
  abortUpload();
  ota::abort();
  out::printf("[%7lu] App getrennt\n", millis());
}

void handleLine(const String &text) {
  const uint32_t t0 = micros();
  const bool measure = upload.active;  // Messung: Verarbeitungszeit waehrend eines Uploads
  JsonDocument req;
  JsonDocument res;
  if (deserializeJson(req, text) != DeserializationError::Ok || !req.is<JsonObject>()) {
    res["ok"] = false;
    res["error"] = "bad_json";
  } else {
    res["id"] = req["id"];
    const char *cmd = req["cmd"] | "";
    const Command *found = nullptr;
    for (const Command &c : COMMANDS) {
      if (strcmp(c.name, cmd) == 0) found = &c;
    }

    lastMessageAt = millis();
    if (!connected) onConnect();

    const char *error = "unknown_cmd";
    if (found) {
      if (found->needsStorage && (!storage::mounted() || storage::driveEnabled())) {
        error = "storage_unavailable";
      } else {
        error = found->handler(req.as<JsonObjectConst>(), res.as<JsonObject>());
      }
    }
    res["ok"] = error == nullptr;
    if (error) res["error"] = error;
  }
  // Erst komplett aufbauen, dann mit Zeitlimit senden (Serial.write() kann sonst ewig warten)
  static String reply;
  reply = "";
  serializeJson(res, reply);
  reply += '\n';
  // Liest der PC nicht, wird die Antwort verworfen; die App meldet dann eine Zeitueberschreitung
  out::write(reply.c_str(), reply.length());
  if (measure && upload.active) upload.processUs += micros() - t0;
}

// Ein empfangenes Zeichen verarbeiten; vollstaendige JSON-Zeilen werden sofort beantwortet
void receive(char c) {
  if (c == '\r') return;
  if (c == '\n') {
    if (!lineTooLong && line.length() > 0 && line[0] == '{') {
      handleLine(line);
    }
    line = "";
    lineTooLong = false;
    return;
  }
  // Serieller Monitor: einzelnes 'i' (ohne Enter) fragt die Systeminfos ab
  if (line.length() == 0 && c == 'i') {
    infoRequested = true;
    return;
  }
  if (line.length() >= LINE_LIMIT) {
    lineTooLong = true;
    return;
  }
  line += c;
}

}  // namespace

namespace applink {

void begin() {
  Serial.setRxBufferSize(RX_BUFFER);
  line.reserve(LINE_LIMIT);
}

void update() {
  // Blockweise lesen. Ist eine Nachricht angefangen, bis zu 50 ms auf den Rest warten,
  // statt zwischendurch die Anzeige zu rechnen (sonst kostet jeder Upload-Block mehrere Schleifenrunden).
  constexpr uint32_t LINE_WAIT_MS = 50;
  // Kommen ununterbrochen Daten (Upload), spaetestens nach MAX_BUSY_MS zurueckkehren,
  // damit die Anzeige (Fortschritt) zwischendurch gezeichnet wird.
  constexpr uint32_t MAX_BUSY_MS = 100;
  uint8_t buf[512];
  const uint32_t start = millis();
  uint32_t waitStart = start;
  while (millis() - start < MAX_BUSY_MS) {
    const int available = Serial.available();
    if (available <= 0) {
      if (line.length() == 0 || millis() - waitStart >= LINE_WAIT_MS) break;
      delay(0);
      continue;
    }
    const size_t n = Serial.read(buf, min<size_t>(available, sizeof(buf)));
    waitStart = millis();
    for (size_t i = 0; i < n; ++i) {
      receive((char)buf[i]);
    }
  }

  if (connected && millis() - lastMessageAt >= config::APP_TIMEOUT_MS) {
    onDisconnect();
  }
}

bool appConnected() {
  return connected;
}

bool takeInfoRequest() {
  const bool r = infoRequested;
  infoRequested = false;
  return r;
}

}  // namespace applink
