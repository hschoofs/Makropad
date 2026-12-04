#include "gifs.h"

#include <Arduino.h>
#include <LittleFS.h>

#include <algorithm>
#include <vector>

#include "config.h"

namespace {

std::vector<String> files;
size_t nextIndex = 0;
uint8_t *buffer = nullptr;

bool isGif(const String &path) {
  String lower = path;
  lower.toLowerCase();
  return lower.endsWith(".gif");
}

}  // namespace

namespace gifs {

bool begin() {
  // true = beim ersten Start formatieren, falls die Partition noch leer ist
  if (!LittleFS.begin(true)) {
    return false;
  }
  File dir = LittleFS.open(config::GIF_DIR);
  if (!dir || !dir.isDirectory()) {
    return true;  // kein GIF-Ordner: Bildschirmschoner nutzt die Ringe
  }
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    if (!f.isDirectory() && isGif(f.path())) {
      files.push_back(f.path());
    }
  }
  std::sort(files.begin(), files.end(), [](const String &a, const String &b) { return a < b; });
  return true;
}

int count() {
  return files.size();
}

bool loadNext(const uint8_t *&data, size_t &size, const char *&name) {
  // Jede Datei hoechstens einmal versuchen, damit eine defekte Datei nicht blockiert
  for (size_t attempt = 0; attempt < files.size(); ++attempt) {
    const String &path = files[nextIndex];
    nextIndex = (nextIndex + 1) % files.size();

    File f = LittleFS.open(path, "r");
    if (!f) continue;
    const size_t fileSize = f.size();
    if (fileSize == 0 || fileSize > config::GIF_MAX_BYTES) continue;

    free(buffer);
    buffer = static_cast<uint8_t *>(heap_caps_malloc(fileSize, MALLOC_CAP_SPIRAM));
    if (!buffer) continue;
    if (f.read(buffer, fileSize) != fileSize) continue;

    data = buffer;
    size = fileSize;
    name = path.c_str();
    return true;
  }
  return false;
}

}  // namespace gifs
