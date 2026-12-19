#include "pets.h"

#include <esp_heap_caps.h>
#include <lvgl.h>
#include <src/extra/libs/gif/gifdec.h>

#include <algorithm>
#include <vector>

#include "config.h"
#include "ff.h"
#include "finn_sprites.h"
#include "gifinfo.h"
#include "out.h"
#include "storage.h"

namespace pets {

const char *const ANIM_NAMES[ANIM_COUNT] = {
    "idle", "happy", "annoyed", "look", "mute", "hop", "petted", "lie_down", "sleep",
    "zoom", "dizzy", "yawn",
    "eat", "groom", "stretch", "sneeze", "walk", "play", "trick", "bored", "startle",
    "swat",
};

}  // namespace pets

namespace {

using namespace pets;

static_assert(SIZE == FINN_SIZE, "Bildgroesse der Tiere und des eingebauten Finn muessen gleich sein");

// Ersatz, wenn ein Tier eine Animation nicht hat (Ketten enden immer bei IDLE)
const Anim FALLBACK[ANIM_COUNT] = {
    IDLE, IDLE, IDLE, IDLE, IDLE, IDLE, IDLE, IDLE, IDLE,  // Pflicht: notfalls Grundhaltung
    LOOK,      // zoom
    HOP,       // dizzy
    IDLE,      // yawn
    HAPPY,     // eat
    IDLE,      // groom
    YAWN,      // stretch
    HOP,       // sneeze
    HOP,       // walk
    HAPPY,     // play
    HOP,       // trick
    LIE_DOWN,  // bored
    LOOK,      // startle
    HOP,       // swat
};

constexpr uint32_t DEFAULT_PET_COLOR = 0xFF6FA8;

// Ein Tier, egal ob eingebaut oder geladen
struct PetData {
  String name;
  const uint8_t *const *frames = nullptr;
  int frameCount = 0;
  Clip clips[ANIM_COUNT] = {};
  bool own[ANIM_COUNT] = {};
  uint8_t resolved[ANIM_COUNT] = {};
  const uint32_t *palette = nullptr;
  int paletteSize = 0;
  int headX = 46, headY = 14;       // Finns Kopf (Herzen, Sterne)
  int sleepX = 48, sleepY = 32;     // Finns Kopf im Schlaf ("Z")
  int shadowX = 28, shadowY = 62, shadowR = 24;
  uint32_t petColor = DEFAULT_PET_COLOR;
  bool bone = false;
  bool artLeft = false;  // Bilder schauen nach links (pet.json "facing": "left"); Finn schaut nach rechts
};

void resolveFallbacks(PetData &p) {
  for (int a = 0; a < ANIM_COUNT; ++a) {
    int r = a;
    while (!p.own[r] && r != IDLE) r = FALLBACK[r];
    p.resolved[a] = r;
  }
}

// ---------- eingebauter Finn ----------
const uint16_t FINN_IDLE[] = {FINN_FRAME_BASE, FINN_FRAME_BLINK};
PetData makeBuiltin() {
  PetData builtin;
  builtin.name = "Finn";
  builtin.frames = FINN_FRAMES;
  builtin.frameCount = FINN_FRAME_COUNT;
  builtin.palette = FINN_PALETTE;
  builtin.paletteSize = FINN_PALETTE_SIZE;
  const struct {
    Anim anim;
    int finn;
  } MAP[] = {
      {HAPPY, FINN_HAPPY}, {ANNOYED, FINN_ANNOYED}, {LOOK, FINN_LOOK},         {MUTE, FINN_MUTE},
      {HOP, FINN_HOP},     {PETTED, FINN_PETTED},   {LIE_DOWN, FINN_LIE_DOWN}, {SLEEP, FINN_SLEEP},
      {ZOOM, FINN_ZOOM},   {DIZZY, FINN_DIZZY},     {YAWN, FINN_YAWN},         {SWAT, FINN_SWAT},
      {EAT, FINN_EAT},     {GROOM, FINN_GROOM},     {STRETCH, FINN_STRETCH},   {SNEEZE, FINN_SNEEZE},
      {PLAY, FINN_PLAY},   {TRICK, FINN_TRICK},     {BORED, FINN_BORED},       {STARTLE, FINN_STARTLE},
      {WALK, FINN_WALK},
  };
  builtin.clips[IDLE] = {2, FINN_IDLE, 0};
  builtin.own[IDLE] = true;
  for (const auto &m : MAP) {
    builtin.clips[m.anim] = {FINN_ANIMS[m.finn].count, FINN_ANIMS[m.finn].frames, 0};
    builtin.own[m.anim] = true;
  }
  return builtin;
}

// ---------- geladenes Tier ----------
PetData loaded;
std::vector<uint8_t *> loadedFrames;     // je Bild SIZE x SIZE Byte im PSRAM
std::vector<const uint8_t *> frameTable;  // = loadedFrames, fuer PetData::frames
std::vector<uint16_t> clipIndices;        // Bilder aller Animationen hintereinander
uint32_t loadedPalette[256];

PetData builtin = [] {
  PetData p = makeBuiltin();
  resolveFallbacks(p);
  return p;
}();
const PetData *current = &builtin;
uint32_t rev = 1;

struct Entry {
  String folder;
  String name;
};
std::vector<Entry> entries;
String wanted;          // "" = eingebauter Finn
bool needLoad = true;

String dirPath() {
  return storage::path(config::PET_DIR);
}


void unloadFiles() {
  for (uint8_t *f : loadedFrames) heap_caps_free(f);
  loadedFrames.clear();
  frameTable.clear();
  clipIndices.clear();
  loaded = PetData();
}

// Datei ganz in den PSRAM lesen; nullptr, wenn sie fehlt oder zu gross ist
uint8_t *readFile(const String &path, size_t maxBytes, size_t &size) {
  FIL f;
  if (f_open(&f, path.c_str(), FA_READ) != FR_OK) return nullptr;
  size = f_size(&f);
  uint8_t *data = nullptr;
  if (size > 0 && size <= maxBytes) {
    data = static_cast<uint8_t *>(heap_caps_malloc(size + 1, MALLOC_CAP_SPIRAM));
    UINT read = 0;
    if (data && (f_read(&f, data, size, &read) != FR_OK || read != size)) {
      heap_caps_free(data);
      data = nullptr;
    }
    if (data) data[size] = 0;
  }
  f_close(&f);
  return data;
}

// Farbe in die Palette des Tiers aufnehmen; 0 = kein Platz mehr
uint8_t paletteIndex(uint32_t rgb) {
  for (int i = 1; i < loaded.paletteSize; ++i) {
    if (loadedPalette[i] == rgb) return i;
  }
  if (loaded.paletteSize >= 256) return 0;
  loadedPalette[loaded.paletteSize] = rgb;
  return loaded.paletteSize++;
}

// Alle Bilder eines GIFs entpacken und anhaengen. Durchsichtige Stellen und Teilbilder werden wie in einem
// Bildbetrachter zusammengesetzt (auch optimierte GIFs aus anderen Programmen). false bei Fehler.
bool loadGif(const String &path, const char *label, std::vector<uint16_t> &indices) {
  size_t size = 0;
  uint8_t *data = readFile(path, config::PET_GIF_MAX_BYTES, size);
  if (!data) return false;
  bool ok = false;
  const int images = gifinfo::scan(data, size, nullptr);
  gd_GIF *gif = images > 0 ? gd_open_gif_data(data) : nullptr;
  if (!gif) {
    out::printf("Tier: %s ist kein gueltiges GIF\n", label);
  } else if (gif->width != SIZE || gif->height != SIZE) {
    out::printf("Tier: %s muss %dx%d Pixel haben (hat %dx%d)\n", label, SIZE, SIZE, gif->width, gif->height);
  } else {
    static uint8_t composite[SIZE * SIZE];  // nicht auf dem Stack (Haupt-Task hat nur 8 KB)
    memset(composite, 0, sizeof(composite));
    uint8_t prevDisposal = 0;
    uint16_t px = 0, py = 0, pw = 0, ph = 0;
    ok = true;
    for (int n = 0; n < images && ok; ++n) {
      if ((int)loadedFrames.size() >= config::PET_MAX_FRAMES) {
        out::printf("Tier: zu viele Bilder (max. %d)\n", config::PET_MAX_FRAMES);
        ok = false;
        break;
      }
      if (gd_get_frame(gif) != 1) {
        out::printf("Tier: %s Bild %d defekt\n", label, n);
        ok = false;
        break;
      }
      // vorheriges Bild "auf Hintergrund zuruecksetzen" -> durchsichtig
      if (prevDisposal == 2) {
        for (int y = py; y < py + ph && y < SIZE; ++y) memset(composite + y * SIZE + px, 0, min<int>(pw, SIZE - px));
      }
      uint16_t map[256];
      for (uint16_t &m : map) m = 0xFFFF;
      const gd_Palette *pal = gif->palette;
      for (int y = gif->fy; y < gif->fy + gif->fh && y < SIZE; ++y) {
        for (int x = gif->fx; x < gif->fx + gif->fw && x < SIZE; ++x) {
          const uint8_t idx = gif->frame[y * gif->width + x];
          if (gif->gce.transparency && idx == gif->gce.tindex) continue;  // altes Pixel bleibt
          if (map[idx] == 0xFFFF) {
            const uint8_t *c = &pal->colors[idx * 3];
            map[idx] = paletteIndex(((uint32_t)c[0] << 16) | (c[1] << 8) | c[2]);
            if (map[idx] == 0 && ok) {  // einmal melden, nicht fuer jede weitere Farbe
              out::printf("Tier: mehr als 255 Farben (ab %s), tools/make_pet.py reduziert sie\n", label);
              ok = false;
            }
          }
          composite[y * SIZE + x] = map[idx];
        }
      }
      prevDisposal = gif->gce.disposal;
      px = gif->fx;
      py = gif->fy;
      pw = gif->fw;
      ph = gif->fh;
      uint8_t *frame = static_cast<uint8_t *>(heap_caps_malloc(SIZE * SIZE, MALLOC_CAP_SPIRAM));
      if (!frame) {
        out::println("Tier: kein Speicher");
        ok = false;
        break;
      }
      memcpy(frame, composite, sizeof(composite));
      indices.push_back(loadedFrames.size());
      loadedFrames.push_back(frame);
    }
  }
  if (gif) gd_close_gif(gif);
  heap_caps_free(data);
  return ok;
}

// [x, y] bzw. [x, y, r] aus pet.json
void readPoint(JsonVariantConst v, int &x, int &y, int *r = nullptr) {
  if (!v.is<JsonArrayConst>()) return;
  JsonArrayConst a = v.as<JsonArrayConst>();
  if (a.size() >= 2) {
    x = constrain(a[0].as<int>(), 0, SIZE - 1);
    y = constrain(a[1].as<int>(), 0, SIZE - 1);
  }
  if (r && a.size() >= 3) *r = constrain(a[2].as<int>(), 0, SIZE / 2);
}

bool loadFolder(const String &folder) {
  unloadFiles();
  const String dir = dirPath() + "/" + folder;
  loaded.name = folder;
  loaded.paletteSize = 1;  // 0 = durchsichtig
  loadedPalette[0] = 0;

  uint16_t timing[ANIM_COUNT] = {};
  size_t size = 0;
  uint8_t *json = readFile(dir + "/pet.json", 8 * 1024, size);
  if (json) {
    JsonDocument doc;
    if (deserializeJson(doc, reinterpret_cast<const char *>(json), size) == DeserializationError::Ok) {
      if (doc["name"].is<const char *>()) loaded.name = doc["name"].as<const char *>();
      readPoint(doc["head"], loaded.headX, loaded.headY);
      readPoint(doc["sleep_head"], loaded.sleepX, loaded.sleepY);
      readPoint(doc["shadow"], loaded.shadowX, loaded.shadowY, &loaded.shadowR);
      if (doc["pet_color"].is<const char *>()) {
        loaded.petColor = strtoul(doc["pet_color"].as<const char *>(), nullptr, 16) & 0xFFFFFF;
      }
      loaded.bone = strcmp(doc["treat"] | "fish", "bone") == 0;
      loaded.artLeft = strcmp(doc["facing"] | "right", "left") == 0;
      for (int a = 0; a < ANIM_COUNT; ++a) {
        const int ms = doc["timing"][ANIM_NAMES[a]] | 0;
        timing[a] = constrain(ms, 0, 2000);
      }
    } else {
      out::printf("Tier %s: pet.json defekt, Standardwerte\n", folder.c_str());
    }
    heap_caps_free(json);
  }

  // Bilder laden; die Bild-Listen erst am Ende verknuepfen (der Vektor waechst noch)
  int start[ANIM_COUNT] = {};
  int count[ANIM_COUNT] = {};
  for (int a = 0; a < ANIM_COUNT; ++a) {
    const String file = String(ANIM_NAMES[a]) + ".gif";
    const size_t before = clipIndices.size();
    std::vector<uint16_t> indices;
    FILINFO info;
    if (f_stat((dir + "/" + file).c_str(), &info) != FR_OK) continue;
    if (!loadGif(dir + "/" + file, file.c_str(), indices) || indices.empty() || indices.size() > 255) {
      if (a == IDLE) return false;
      continue;
    }
    start[a] = before;
    count[a] = indices.size();
    clipIndices.insert(clipIndices.end(), indices.begin(), indices.end());
    loaded.own[a] = true;
  }
  if (!loaded.own[IDLE]) {
    out::printf("Tier %s: idle.gif fehlt\n", folder.c_str());
    return false;
  }
  for (int a = 0; a < REQUIRED_COUNT; ++a) {
    if (!loaded.own[a]) out::printf("Tier %s: %s.gif fehlt (Ersatz: Grundhaltung)\n", folder.c_str(), ANIM_NAMES[a]);
  }
  frameTable.assign(loadedFrames.begin(), loadedFrames.end());
  loaded.frames = frameTable.data();
  loaded.frameCount = frameTable.size();
  loaded.palette = loadedPalette;
  for (int a = 0; a < ANIM_COUNT; ++a) {
    if (loaded.own[a]) loaded.clips[a] = {(uint8_t)count[a], clipIndices.data() + start[a], timing[a]};
  }
  return true;
}

// Pruefsumme ueber alle eigenen Animationen (Farben, nicht Indizes): gleiches Aussehen = gleiche Zahl.
// So laesst sich pruefen, ob ein Tier vom Laufwerk pixelgenau dem eingebauten entspricht.
uint32_t checksum(const PetData &p) {
  uint32_t h = 2166136261u;
  auto mix = [&](uint32_t v) {
    for (int i = 0; i < 4; ++i) {
      h ^= (v >> (i * 8)) & 0xFF;
      h *= 16777619u;
    }
  };
  for (int a = 0; a < ANIM_COUNT; ++a) {
    if (!p.own[a]) continue;
    mix(a);
    mix(p.clips[a].count);
    for (int i = 0; i < p.clips[a].count; ++i) {
      const uint8_t *f = p.frames[p.clips[a].frames[i]];
      for (int k = 0; k < SIZE * SIZE; ++k) mix(f[k] ? p.palette[f[k]] : 0x1000000);
    }
  }
  return h;
}

void report(const PetData &p, const char *source) {
  int anims = 0, frames = 0;
  for (int a = 0; a < ANIM_COUNT; ++a) {
    if (p.own[a]) {
      ++anims;
      frames += p.clips[a].count;
    }
  }
  out::printf("Tier %s (%s): %d Animationen, %d Bilder, %d Farben, Pruefsumme %08lX\n", p.name.c_str(), source,
              anims, frames, p.paletteSize - 1, (unsigned long)checksum(p));
}

String readName(const String &folder) {
  size_t size = 0;
  uint8_t *json = readFile(dirPath() + "/" + folder + "/pet.json", 8 * 1024, size);
  String name = folder;
  if (json) {
    JsonDocument doc;
    if (deserializeJson(doc, reinterpret_cast<const char *>(json), size) == DeserializationError::Ok &&
        doc["name"].is<const char *>()) {
      name = doc["name"].as<const char *>();
    }
    heap_caps_free(json);
  }
  return name;
}

}  // namespace

namespace pets {

void scan() {
  entries.clear();
  needLoad = true;
  if (!storage::mounted()) return;
  const String dir = dirPath();
  FF_DIR d;
  const FRESULT opened = f_opendir(&d, dir.c_str());
  if (opened != FR_OK) {
    out::printf("Haustiere: Ordner %s fehlt (%d)\n", config::PET_DIR, (int)opened);
    if (!storage::driveEnabled()) f_mkdir(dir.c_str());  // anlegen, damit man ihn auf dem Laufwerk findet
    return;
  }
  FILINFO info;
  std::vector<String> folders;
  while (f_readdir(&d, &info) == FR_OK && info.fname[0] != '\0') {
    if (!(info.fattrib & AM_DIR) || (info.fattrib & (AM_HID | AM_SYS))) continue;  // Dateien (README), Systemordner
    if (!validFolder(info.fname)) continue;  // ".", ".."
    folders.push_back(info.fname);
  }
  f_closedir(&d);
  for (const String &f : folders) {
    entries.push_back({f, readName(f)});
    // Ein Tier-Ordner braucht idle.gif; liegt ein weiterer Ordner dazwischen (pets/pets/...), Hinweis geben
    FILINFO probe;
    if (f_stat((dir + "/" + f + "/idle.gif").c_str(), &probe) != FR_OK) {
      out::printf("Haustiere: %s/%s hat kein idle.gif\n", config::PET_DIR, f.c_str());
    }
  }
  String list;
  for (const Entry &e : entries) list += (list.isEmpty() ? "" : ", ") + e.folder;
  out::printf("Haustiere: %d Ordner in %s%s%s\n", (int)entries.size(), config::PET_DIR, list.isEmpty() ? "" : ": ",
              list.c_str());
  std::sort(entries.begin(), entries.end(),
            [](const Entry &a, const Entry &b) { return a.name.compareTo(b.name) < 0; });
}

int count() {
  return entries.size();
}

const char *folder(int index) {
  return index >= 0 && index < count() ? entries[index].folder.c_str() : "";
}

const char *name(int index) {
  return index >= 0 && index < count() ? entries[index].name.c_str() : "";
}

void select(const char *folderName) {
  if (wanted.equalsIgnoreCase(folderName)) return;
  wanted = folderName;
  needLoad = true;
}

bool update() {
  if (!needLoad || storage::busy()) return false;
  needLoad = false;
  const PetData *before = current;
  current = &builtin;
  if (!wanted.isEmpty() && storage::mounted()) {
    const uint32_t t0 = millis();
    if (loadFolder(wanted)) {
      resolveFallbacks(loaded);
      current = &loaded;
      out::printf("Tier %s in %lu ms geladen\n", wanted.c_str(), (unsigned long)(millis() - t0));
    } else {
      unloadFiles();
      out::printf("Tier %s nicht ladbar, nehme Finn\n", wanted.c_str());
    }
  } else {
    unloadFiles();
  }
  report(*current, current == &builtin ? "eingebaut" : wanted.c_str());
  if (current == before && current == &builtin) return false;
  ++rev;
  return true;
}

uint32_t revision() {
  return rev;
}

const char *currentName() {
  return current->name.c_str();
}

bool has(Anim a) {
  return current->own[a];
}

const Clip &clip(Anim a) {
  return current->clips[current->resolved[a]];
}

const uint8_t *frame(uint16_t index) {
  return index < current->frameCount ? current->frames[index] : current->frames[current->clips[IDLE].frames[0]];
}

int paletteSize() {
  return current->paletteSize;
}

uint32_t paletteColor(int index) {
  return index >= 0 && index < current->paletteSize ? current->palette[index] : 0;
}

bool mirrored() { return current->artLeft != config::PET_FACE_LEFT; }
static int displayX(int x) { return mirrored() ? SIZE - 1 - x : x; }
int headX() { return displayX(current->headX); }
int headY() { return current->headY; }
int sleepHeadX() { return displayX(current->sleepX); }
int sleepHeadY() { return current->sleepY; }
int shadowX() { return displayX(current->shadowX); }
int shadowY() { return current->shadowY; }
int shadowRadius() { return current->shadowR; }
uint32_t petColor() { return current->petColor; }
bool treatIsBone() { return current->bone; }

void listJson(JsonArray out) {
  JsonObject finn = out.add<JsonObject>();
  finn["id"] = "";
  finn["name"] = "Finn";
  for (const Entry &e : entries) {
    JsonObject o = out.add<JsonObject>();
    o["id"] = e.folder;
    o["name"] = e.name;
  }
}

bool validFolder(const char *f) {
  const size_t len = strlen(f);
  if (len < 1 || len > 32 || f[0] == '.') return false;
  return strpbrk(f, "/\\:*?\"<>|") == nullptr;
}

}  // namespace pets
