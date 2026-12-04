#include "storage.h"

#include <USBMSC.h>
#include <esp_partition.h>
#include <freertos/semphr.h>

#include "config.h"
#include "diskio_impl.h"
#include "ff.h"

namespace {

constexpr const char *PARTITION_LABEL = "storage";
constexpr uint32_t SECTOR_SIZE = 512;        // Sektorgroesse fuer PC und FatFs
constexpr uint32_t ERASE_SIZE = 4096;        // kleinste loeschbare Flash-Einheit
constexpr uint32_t FLUSH_AFTER_MS = 300;     // Schreibcache nach so viel Ruhe sichern
constexpr uint32_t REMOUNT_AFTER_MS = 1500;  // nach so viel Ruhe neu einbinden, wenn der PC geschrieben hat

const esp_partition_t *part = nullptr;
SemaphoreHandle_t lock = nullptr;

// ---------- Sektor-Schicht mit 4-KB-Schreibcache ----------
// Flash kann nur in 4-KB-Bloecken geloescht werden. Schreibzugriffe landen im Cache;
// erst beim Wechsel auf einen anderen Block oder nach kurzer Ruhe wird geloescht und geschrieben.
uint8_t *cache = nullptr;
int32_t cachedBlock = -1;
bool dirty = false;
volatile uint32_t lastWriteMs = 0;
volatile uint32_t hostWrites = 0;  // Zaehler fuer Schreibzugriffe des PCs

bool flushLocked() {
  if (!dirty) return true;
  const uint32_t addr = cachedBlock * ERASE_SIZE;
  const bool ok = esp_partition_erase_range(part, addr, ERASE_SIZE) == ESP_OK &&
                  esp_partition_write(part, addr, cache, ERASE_SIZE) == ESP_OK;
  dirty = false;
  return ok;
}

bool loadLocked(int32_t block) {
  if (block == cachedBlock) return true;
  if (!flushLocked()) return false;
  cachedBlock = -1;
  if (esp_partition_read(part, block * ERASE_SIZE, cache, ERASE_SIZE) != ESP_OK) return false;
  cachedBlock = block;
  return true;
}

bool readBytes(uint32_t addr, uint8_t *buf, uint32_t len) {
  if (addr + len > part->size) return false;
  bool ok = true;
  xSemaphoreTake(lock, portMAX_DELAY);
  while (len > 0 && ok) {
    const int32_t block = addr / ERASE_SIZE;
    const uint32_t inBlock = addr % ERASE_SIZE;
    const uint32_t chunk = min(len, ERASE_SIZE - inBlock);
    if (block == cachedBlock) {
      memcpy(buf, cache + inBlock, chunk);
    } else {
      ok = esp_partition_read(part, addr, buf, chunk) == ESP_OK;
    }
    addr += chunk;
    buf += chunk;
    len -= chunk;
  }
  xSemaphoreGive(lock);
  return ok;
}

bool writeBytes(uint32_t addr, const uint8_t *buf, uint32_t len) {
  if (addr + len > part->size) return false;
  bool ok = true;
  xSemaphoreTake(lock, portMAX_DELAY);
  while (len > 0 && ok) {
    const int32_t block = addr / ERASE_SIZE;
    const uint32_t inBlock = addr % ERASE_SIZE;
    const uint32_t chunk = min(len, ERASE_SIZE - inBlock);
    ok = loadLocked(block);
    if (ok) {
      memcpy(cache + inBlock, buf, chunk);
      dirty = true;
    }
    addr += chunk;
    buf += chunk;
    len -= chunk;
  }
  lastWriteMs = millis();
  xSemaphoreGive(lock);
  return ok;
}

void flush() {
  xSemaphoreTake(lock, portMAX_DELAY);
  flushLocked();
  xSemaphoreGive(lock);
}

uint32_t sectorCount() {
  return part->size / SECTOR_SIZE;
}

// ---------- FatFs-Treiber (Board-Seite) ----------
BYTE pdrv = 0xFF;
FATFS fs;
bool isMounted = false;
char drive[4] = "0:";

DSTATUS diskInit(BYTE) { return 0; }
DSTATUS diskStatus(BYTE) { return 0; }

DRESULT diskRead(BYTE, BYTE *buf, uint32_t sector, unsigned count) {
  return readBytes(sector * SECTOR_SIZE, buf, count * SECTOR_SIZE) ? RES_OK : RES_ERROR;
}

DRESULT diskWrite(BYTE, const BYTE *buf, uint32_t sector, unsigned count) {
  return writeBytes(sector * SECTOR_SIZE, buf, count * SECTOR_SIZE) ? RES_OK : RES_ERROR;
}

DRESULT diskIoctl(BYTE, BYTE cmd, void *buf) {
  switch (cmd) {
    case CTRL_SYNC:
      flush();
      return RES_OK;
    case GET_SECTOR_COUNT:
      *static_cast<DWORD *>(buf) = sectorCount();
      return RES_OK;
    case GET_SECTOR_SIZE:
      *static_cast<WORD *>(buf) = SECTOR_SIZE;
      return RES_OK;
    case GET_BLOCK_SIZE:
      *static_cast<DWORD *>(buf) = ERASE_SIZE / SECTOR_SIZE;
      return RES_OK;
  }
  return RES_PARERR;
}

const ff_diskio_impl_t DISKIO = {diskInit, diskStatus, diskRead, diskWrite, diskIoctl};

bool mount() {
  f_mount(nullptr, drive, 0);
  isMounted = f_mount(&fs, drive, 1) == FR_OK;
  return isMounted;
}

// ---------- USB-Laufwerk (PC-Seite) ----------
USBMSC msc;

int32_t mscRead(uint32_t lba, uint32_t offset, void *buffer, uint32_t size) {
  return readBytes(lba * SECTOR_SIZE + offset, static_cast<uint8_t *>(buffer), size) ? size : -1;
}

int32_t mscWrite(uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t size) {
  if (!writeBytes(lba * SECTOR_SIZE + offset, buffer, size)) return -1;
  hostWrites = hostWrites + 1;
  return size;
}

bool mscStartStop(uint8_t, bool start, bool loadEject) {
  if (loadEject && !start) {
    flush();  // "Auswerfen" im Explorer: alles sichern
  }
  return true;
}

// ---------- Aenderungen durch den PC ----------
uint32_t seenWrites = 0;
bool changed = false;

// ---------- Laufwerk sichtbar? ----------
bool driveOn = false;
uint32_t driveOnSince = 0;

}  // namespace

namespace storage {

bool begin() {
  part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, PARTITION_LABEL);
  if (!part) return false;
  lock = xSemaphoreCreateMutex();
  cache = static_cast<uint8_t *>(heap_caps_malloc(ERASE_SIZE, MALLOC_CAP_INTERNAL));
  if (!lock || !cache) return false;

  if (ff_diskio_get_drive(&pdrv) != ESP_OK) return false;
  ff_diskio_register(pdrv, &DISKIO);
  drive[0] = '0' + pdrv;

  // Noch kein FAT (erster Start oder vorher LittleFS): selbst formatieren, bevor der PC das Laufwerk sieht
  if (!mount()) {
    void *work = malloc(FF_MAX_SS);
    if (work) {
      f_mkfs(drive, FM_FAT | FM_SFD, 0, work, FF_MAX_SS);
      free(work);
      flush();
    }
    mount();
  }

  msc.vendorID("Makropad");
  msc.productID("GIF-Speicher");
  msc.productRevision("1.0");
  msc.onRead(mscRead);
  msc.onWrite(mscWrite);
  msc.onStartStop(mscStartStop);
  msc.mediaPresent(false);  // wie ein leerer Kartenleser, bis das Laufwerk eingeschaltet wird
  msc.begin(sectorCount(), SECTOR_SIZE);
  return isMounted;
}

void update() {
  if (!part) return;
  const uint32_t now = millis();
  const uint32_t idle = now - lastWriteMs;

  if (dirty && idle >= FLUSH_AFTER_MS) {
    flush();
  }
  // Der PC hat geschrieben: nach kurzer Ruhe neu einbinden, damit das Board den neuen Stand sieht
  const uint32_t writes = hostWrites;
  if (writes != seenWrites && idle >= REMOUNT_AFTER_MS) {
    seenWrites = writes;
    mount();
    changed = true;
  }

  // Automatisch schliessen, wenn eine Weile nichts geschrieben wurde
  if (driveOn && now - driveOnSince >= config::DRIVE_AUTO_CLOSE_MS && idle >= config::DRIVE_AUTO_CLOSE_MS) {
    setDriveEnabled(false);
  }
}

bool mounted() {
  return isMounted;
}

void setDriveEnabled(bool enabled) {
  if (!part || enabled == driveOn) return;
  if (!enabled) flush();
  driveOn = enabled;
  driveOnSince = millis();
  msc.mediaPresent(enabled);
}

bool driveEnabled() {
  return driveOn;
}

bool busy() {
  return hostWrites != seenWrites;
}

bool takeChanged() {
  const bool c = changed;
  changed = false;
  return c;
}

String path(const char *relative) {
  String p = drive;
  if (relative[0] != '/') p += '/';
  p += relative;
  return p;
}

uint32_t totalKB() {
  if (!isMounted) return 0;
  return (fs.n_fatent - 2) * fs.csize * (SECTOR_SIZE / 512) / 2;
}

uint32_t freeKB() {
  if (!isMounted) return 0;
  FATFS *f;
  DWORD freeClusters;
  if (f_getfree(drive, &freeClusters, &f) != FR_OK) return 0;
  return freeClusters * f->csize * (SECTOR_SIZE / 512) / 2;
}

}  // namespace storage
