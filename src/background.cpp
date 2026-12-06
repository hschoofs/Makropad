#include "background.h"

#include <esp_heap_caps.h>
#include <lvgl.h>
#include <src/extra/libs/gif/gifdec.h>

#include <algorithm>
#include <vector>

#include "config.h"
#include "finn_sprites.h"
#include "ff.h"
#include "gifs.h"
#include "out.h"
#include "storage.h"

namespace {

constexpr uint32_t MIN_FRAME_MS = 50;      // schneller muss ein Hintergrund nicht laufen
constexpr uint32_t DEFAULT_FRAME_MS = 150;  // GIF ohne Zeitangabe

std::vector<String> files;
String wanted;            // gewaehlte Datei ("" = keiner)
bool needLoad = true;     // beim naechsten update() (neu) laden

uint8_t *data = nullptr;  // ganze GIF-Datei (PSRAM), der Decoder liest daraus
gd_GIF *gif = nullptr;
uint16_t *pix = nullptr;  // aktuelles Bild, SIZE x SIZE
bool animated = false;  // mehr als ein Bild
uint32_t nextFrameAt = 0;
int posX = background::FINN_DEFAULT;
int posY = background::FINN_DEFAULT;

bool isGif(const String &name) {
  if (name.startsWith("._") || name.startsWith(".")) return false;  // macOS-Begleitdateien
  String lower = name;
  lower.toLowerCase();
  return lower.endsWith(".gif");
}

String dirPath() {
  return storage::path(config::BACKGROUND_DIR);
}

void unload() {
  if (gif) gd_close_gif(gif);
  gif = nullptr;
  free(data);
  data = nullptr;
}

// Unterbloecke ueberspringen; liefert die Position hinter dem Block-Ende. 'text' sammelt den Inhalt (optional).
size_t skipSubBlocks(const uint8_t *d, size_t n, size_t p, String *text) {
  while (p < n && d[p] != 0) {
    const size_t len = d[p];
    if (text) {
      for (size_t k = 1; k <= len && p + k < n; ++k) *text += (char)d[p + k];
    }
    p += len + 1;
  }
  return p + 1;
}

// GIF durchgehen: Anzahl der Bilder und Finns Position aus einem Kommentar ("finn_x=12 finn_y=8")
int parseInfo(const uint8_t *d, size_t n) {
  posX = posY = background::FINN_DEFAULT;
  if (n < 13) return 0;
  size_t p = 13;
  if (d[10] & 0x80) p += 3 * (1 << ((d[10] & 7) + 1));  // globale Farbtabelle
  int images = 0;
  while (p < n) {
    const uint8_t type = d[p++];
    if (type == 0x21 && p < n) {  // Erweiterung
      const uint8_t label = d[p++];
      String text;
      p = skipSubBlocks(d, n, p, label == 0xFE ? &text : nullptr);
      if (label != 0xFE) continue;
      const int ix = text.indexOf("finn_x=");
      const int iy = text.indexOf("finn_y=");
      if (ix >= 0) posX = constrain(text.substring(ix + 7).toInt(), 0, background::SIZE - FINN_SIZE);
      if (iy >= 0) posY = constrain(text.substring(iy + 7).toInt(), 0, background::SIZE - FINN_SIZE);
    } else if (type == 0x2C && p + 9 <= n) {  // Bild
      const uint8_t flags = d[p + 8];
      p += 9;
      if (flags & 0x80) p += 3 * (1 << ((flags & 7) + 1));  // lokale Farbtabelle
      p = skipSubBlocks(d, n, p + 1, nullptr);             // +1: LZW-Startgroesse
      ++images;
    } else {
      break;  // Ende (0x3B) oder unbekannt
    }
  }
  return images;
}

// Naechstes Bild entpacken und nach 'pix' uebernehmen; false bei Fehler
bool nextFrame(uint32_t now) {
  int r = gd_get_frame(gif);
  if (r == 0) {  // Ende der Datei (GIF ohne Endlosschleifen-Kennung): von vorn
    gd_rewind(gif);
    r = gd_get_frame(gif);
  }
  if (r != 1) return false;
  gd_render_frame(gif, gif->canvas);
  // Leinwand des Decoders: je Pixel 2 Byte Farbe (lv_color_t) + 1 Byte Deckkraft
  const uint8_t *c = gif->canvas;
  for (int i = 0; i < background::SIZE * background::SIZE; ++i, c += 3) {
    pix[i] = c[2] ? (uint16_t)(c[0] | (c[1] << 8)) : 0;
  }
  const uint32_t ms = gif->gce.delay ? gif->gce.delay * 10 : DEFAULT_FRAME_MS;
  nextFrameAt = now + max(ms, MIN_FRAME_MS);
  return true;
}

bool load(uint32_t now) {
  unload();
  if (wanted.isEmpty() || !storage::mounted()) return false;
  if (!pix) {
    pix = static_cast<uint16_t *>(heap_caps_malloc(background::SIZE * background::SIZE * 2, MALLOC_CAP_SPIRAM));
    if (!pix) return false;
  }
  const String path = dirPath() + "/" + wanted;
  FIL f;
  if (f_open(&f, path.c_str(), FA_READ) != FR_OK) {
    out::printf("Hintergrund %s fehlt\n", wanted.c_str());
    return false;
  }
  const size_t size = f_size(&f);
  bool ok = size > 13 && size <= config::BACKGROUND_MAX_BYTES;
  if (ok) {
    data = static_cast<uint8_t *>(heap_caps_malloc(size, MALLOC_CAP_SPIRAM));
    UINT read = 0;
    ok = data && f_read(&f, data, size, &read) == FR_OK && read == size;
  }
  f_close(&f);
  if (ok) {
    gif = gd_open_gif_data(data);
    ok = gif && gif->width == background::SIZE && gif->height == background::SIZE;
    if (!ok) out::printf("Hintergrund %s: muss ein GIF mit %dx%d Pixeln sein\n", wanted.c_str(), background::SIZE,
                         background::SIZE);
  }
  if (ok) {
    animated = parseInfo(data, size) > 1;
    ok = nextFrame(now);
  }
  if (!ok) {
    unload();
    return false;
  }
  out::printf("Hintergrund %s geladen (Finn bei %d,%d)\n", wanted.c_str(), posX, posY);
  return true;
}

}  // namespace

namespace background {

void scan() {
  files.clear();
  needLoad = true;
  if (!storage::mounted()) return;
  const String dir = dirPath();
  FF_DIR d;
  if (f_opendir(&d, dir.c_str()) != FR_OK) {
    // Ordner anlegen, damit man ihn auf dem Laufwerk findet (nicht, waehrend der PC darauf schreibt)
    if (!storage::driveEnabled()) f_mkdir(dir.c_str());
    return;
  }
  FILINFO info;
  while (f_readdir(&d, &info) == FR_OK && info.fname[0] != '\0') {
    if (info.fattrib & (AM_DIR | AM_HID | AM_SYS)) continue;
    const String name = info.fname;
    if (isGif(name)) files.push_back(name);
  }
  f_closedir(&d);
  std::sort(files.begin(), files.end());
}

int count() {
  return files.size();
}

const char *fileName(int index) {
  return index >= 0 && index < (int)files.size() ? files[index].c_str() : "";
}

void select(const char *name) {
  if (wanted.equalsIgnoreCase(name)) return;
  wanted = name;
  needLoad = true;
}

bool update(uint32_t now) {
  if (needLoad) {
    if (storage::busy()) return false;  // der PC schreibt gerade
    const bool had = gif != nullptr;
    needLoad = false;
    return load(now) || had;
  }
  if (!gif || !animated || (int32_t)(now - nextFrameAt) < 0) return false;
  if (!nextFrame(now)) {
    out::printf("Hintergrund %s: Fehler beim Entpacken\n", wanted.c_str());
    unload();
  }
  return true;
}

bool active() {
  return gif != nullptr;
}

const uint16_t *pixels() {
  return pix;
}

int finnX() {
  return gif ? posX : FINN_DEFAULT;
}

int finnY() {
  return gif ? posY : FINN_DEFAULT;
}

bool validName(const char *name) {
  return gifs::validName(name);
}

void listJson(JsonArray out) {
  for (const String &f : files) out.add(f);
}

}  // namespace background
