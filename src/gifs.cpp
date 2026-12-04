#include "gifs.h"

#include <algorithm>
#include <vector>

#include "config.h"
#include "ff.h"
#include "storage.h"

namespace {

struct GifFile {
  String name;  // Dateiname ohne Pfad
  uint32_t size;
};

std::vector<GifFile> files;
std::vector<String> disabled;  // Dateinamen, Gross-/Kleinschreibung egal (FAT)
size_t nextIndex = 0;
uint8_t *buffer = nullptr;

bool isGif(const String &name) {
  if (name.startsWith("._")) return false;  // macOS-Begleitdateien
  String lower = name;
  lower.toLowerCase();
  return lower.endsWith(".gif");
}

bool isDisabled(const String &name) {
  for (const String &d : disabled) {
    if (d.equalsIgnoreCase(name)) return true;
  }
  return false;
}

String fullPath(const String &name) {
  String base = storage::path(config::GIF_DIR);
  if (!base.endsWith("/")) base += "/";
  return base + name;
}

}  // namespace

namespace gifs {

void scan() {
  files.clear();
  nextIndex = 0;
  if (!storage::mounted()) return;

  FF_DIR dir;
  if (f_opendir(&dir, storage::path(config::GIF_DIR).c_str()) != FR_OK) return;
  FILINFO info;
  while (f_readdir(&dir, &info) == FR_OK && info.fname[0] != '\0') {
    if (info.fattrib & (AM_DIR | AM_HID | AM_SYS)) continue;
    const String name = info.fname;
    if (isGif(name)) {
      files.push_back({name, (uint32_t)info.fsize});
    }
  }
  f_closedir(&dir);
  std::sort(files.begin(), files.end(), [](const GifFile &a, const GifFile &b) { return a.name < b.name; });
}

int count() {
  return files.size();
}

int enabledCount() {
  int n = 0;
  for (const GifFile &f : files) {
    if (!isDisabled(f.name)) ++n;
  }
  return n;
}

bool loadNext(const uint8_t *&data, size_t &size, const char *&name) {
  static String path;
  // Jede Datei hoechstens einmal versuchen, damit eine defekte Datei nicht blockiert
  for (size_t attempt = 0; attempt < files.size(); ++attempt) {
    const GifFile &gif = files[nextIndex];
    nextIndex = (nextIndex + 1) % files.size();
    if (isDisabled(gif.name)) continue;
    path = fullPath(gif.name);

    FIL f;
    if (f_open(&f, path.c_str(), FA_READ) != FR_OK) continue;
    const size_t fileSize = f_size(&f);
    bool ok = fileSize > 0 && fileSize <= config::GIF_MAX_BYTES;
    if (ok) {
      free(buffer);
      buffer = static_cast<uint8_t *>(heap_caps_malloc(fileSize, MALLOC_CAP_SPIRAM));
      UINT read = 0;
      ok = buffer && f_read(&f, buffer, fileSize, &read) == FR_OK && read == fileSize;
    }
    f_close(&f);
    if (!ok) continue;

    data = buffer;
    size = fileSize;
    name = path.c_str();
    return true;
  }
  return false;
}

bool validName(const char *name) {
  const size_t len = strlen(name);
  if (len < 5 || len > 64) return false;
  if (strpbrk(name, "/\\:*?\"<>|") != nullptr) return false;
  if (name[0] == '.') return false;
  return isGif(name);
}

bool setEnabled(const char *name, bool enabled) {
  const auto it = std::find_if(files.begin(), files.end(),
                               [&](const GifFile &f) { return f.name.equalsIgnoreCase(name); });
  if (it == files.end()) return false;
  disabled.erase(std::remove_if(disabled.begin(), disabled.end(),
                                [&](const String &d) { return d.equalsIgnoreCase(name); }),
                 disabled.end());
  if (!enabled) disabled.push_back(it->name);
  return true;
}

void listJson(JsonArray out) {
  for (const GifFile &f : files) {
    JsonObject o = out.add<JsonObject>();
    o["name"] = f.name;
    o["size"] = f.size;
    o["enabled"] = !isDisabled(f.name);
  }
}

void disabledJson(JsonArray out) {
  for (const String &d : disabled) {
    out.add(d);
  }
}

void setDisabled(JsonArrayConst names) {
  disabled.clear();
  for (const char *n : names) {
    if (n && validName(n)) disabled.push_back(n);
  }
}

}  // namespace gifs
