#include "gifs.h"

#include <Arduino.h>

#include <algorithm>
#include <vector>

#include "config.h"
#include "ff.h"
#include "storage.h"

namespace {

std::vector<String> files;
size_t nextIndex = 0;
uint8_t *buffer = nullptr;

bool isGif(const String &name) {
  if (name.startsWith("._")) return false;  // macOS-Begleitdateien
  String lower = name;
  lower.toLowerCase();
  return lower.endsWith(".gif");
}

}  // namespace

namespace gifs {

void scan() {
  files.clear();
  nextIndex = 0;
  if (!storage::mounted()) return;

  const String base = storage::path(config::GIF_DIR);
  FF_DIR dir;
  if (f_opendir(&dir, base.c_str()) != FR_OK) return;
  FILINFO info;
  while (f_readdir(&dir, &info) == FR_OK && info.fname[0] != '\0') {
    if (info.fattrib & (AM_DIR | AM_HID | AM_SYS)) continue;
    const String name = info.fname;
    if (isGif(name)) {
      files.push_back(base + (base.endsWith("/") ? "" : "/") + name);
    }
  }
  f_closedir(&dir);
  std::sort(files.begin(), files.end(), [](const String &a, const String &b) { return a < b; });
}

int count() {
  return files.size();
}

bool loadNext(const uint8_t *&data, size_t &size, const char *&name) {
  // Jede Datei hoechstens einmal versuchen, damit eine defekte Datei nicht blockiert
  for (size_t attempt = 0; attempt < files.size(); ++attempt) {
    const String &path = files[nextIndex];
    nextIndex = (nextIndex + 1) % files.size();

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

}  // namespace gifs
