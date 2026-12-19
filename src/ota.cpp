#include "ota.h"

#include <Arduino.h>
#include <esp_ota_ops.h>

#include "config.h"
#include "out.h"

// Arduino markiert eine neue Firmware sonst schon beim Start als gut (initArduino()).
// Wir entscheiden selbst: erst nach VALID_AFTER_MS ohne Absturz (siehe update()).
extern "C" bool verifyRollbackLater() {
  return true;
}

namespace {

constexpr uint32_t VALID_AFTER_MS = 15000;  // so lange muss eine neue Version laufen, bis sie als gut gilt
constexpr uint32_t RESTART_DELAY_MS = 500;  // Antwort an die App und Anzeige "Neustart" noch durchlassen
constexpr uint8_t IMAGE_MAGIC = 0xE9;       // erstes Byte jedes ESP32-Firmware-Images

// Kennung im Image: die App sucht sie in einer ausgewaehlten Datei, lehnt fremde Firmware ab und zeigt die
// Version an, bevor sie etwas uebertraegt. Format: "MAKROPAD-FIRMWARE:<Version>;"
const char IMAGE_TAG[] = "MAKROPAD-FIRMWARE:" MAKROPAD_FIRMWARE_VERSION ";";

const esp_partition_t *target = nullptr;
esp_ota_handle_t handle = 0;
bool transferActive = false;
uint32_t expected = 0;
uint32_t got = 0;
uint32_t startedAt = 0;
uint32_t restartAt = 0;  // 0 = kein Neustart geplant
bool onProbation = false;

const char *stateName(esp_ota_img_states_t state) {
  switch (state) {
    case ESP_OTA_IMG_NEW: return "neu";
    case ESP_OTA_IMG_PENDING_VERIFY: return "auf Probe";
    case ESP_OTA_IMG_VALID: return "gut";
    case ESP_OTA_IMG_INVALID: return "ungueltig";
    case ESP_OTA_IMG_ABORTED: return "verworfen";
    default: return "?";
  }
}

}  // namespace

namespace ota {

void begin() {
  out::println(IMAGE_TAG);  // benutzt die Kennung, damit der Linker sie nicht entfernt
  const esp_partition_t *running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(running, &state) == ESP_OK) {
    onProbation = state == ESP_OTA_IMG_PENDING_VERIFY;
    out::printf("Firmware: %s (%s)\n", running->label, stateName(state));
  } else {
    out::printf("Firmware: %s\n", running->label);  // per Kabel geflasht
  }
  if (rolledBack()) out::println("Firmware: letzte neue Version ist abgestuerzt, die vorige laeuft wieder");
}

void update() {
  if (onProbation && millis() >= VALID_AFTER_MS) {
    onProbation = false;
    if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
      out::printf("[%7lu] Neue Firmware laeuft stabil, gilt jetzt als gut\n", millis());
    }
  }
  if (restartAt && (int32_t)(millis() - restartAt) >= 0) {
    out::printf("[%7lu] Neustart mit neuer Firmware\n", millis());
    delay(100);
    ESP.restart();
  }
}

const char *start(uint32_t size) {
  abort();
  if (restartAt) return "busy";
  target = esp_ota_get_next_update_partition(nullptr);
  if (!target) return "no_slot";  // alte Partitionstabelle ohne zweiten Platz
  if (size == 0 || size > target->size) return "bad_size";
  // Sequenziell: der Flash wird beim Schreiben Block fuer Block geloescht (alles vorab loeschen dauert
  // mehrere Sekunden, die App wuerde auf die Antwort nicht so lange warten)
  if (esp_ota_begin(target, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK) return "io_error";
  transferActive = true;
  expected = size;
  got = 0;
  startedAt = millis();
  out::printf("[%7lu] Firmware-Update: %lu KB nach %s\n", millis(), (unsigned long)(size / 1024), target->label);
  return nullptr;
}

const char *write(const uint8_t *data, size_t length) {
  if (!transferActive) return "no_upload";
  if (got + length > expected) {
    abort();
    return "bad_size";
  }
  if (got == 0 && (length == 0 || data[0] != IMAGE_MAGIC)) {
    abort();
    return "bad_image";
  }
  if (esp_ota_write(handle, data, length) != ESP_OK) {
    abort();
    return "io_error";
  }
  got += length;
  return nullptr;
}

const char *finish() {
  if (!transferActive) return "no_upload";
  if (got != expected) {
    abort();
    return "incomplete";
  }
  transferActive = false;
  // Prueft das ganze Image (Aufbau, Chip, angehaengte SHA-256-Pruefsumme)
  const esp_err_t ended = esp_ota_end(handle);
  if (ended != ESP_OK) {
    out::printf("[%7lu] Firmware-Update: Image ungueltig (%s)\n", millis(), esp_err_to_name(ended));
    return ended == ESP_ERR_OTA_VALIDATE_FAILED ? "bad_image" : "io_error";
  }
  if (esp_ota_set_boot_partition(target) != ESP_OK) return "io_error";
  out::printf("[%7lu] Firmware-Update: %lu KB in %lu ms empfangen und geprueft\n", millis(),
              (unsigned long)(got / 1024), (unsigned long)(millis() - startedAt));
  restartAt = millis() + RESTART_DELAY_MS;
  if (restartAt == 0) restartAt = 1;
  return nullptr;
}

void abort() {
  if (!transferActive) return;
  esp_ota_abort(handle);
  transferActive = false;
  out::printf("[%7lu] Firmware-Update abgebrochen\n", millis());
}

bool active() {
  return transferActive;
}

uint32_t received() {
  return got;
}

uint32_t size() {
  return expected;
}

uint32_t slotSize() {
  const esp_partition_t *next = esp_ota_get_next_update_partition(nullptr);
  return next ? next->size : 0;
}

const char *runningSlot() {
  return esp_ota_get_running_partition()->label;
}

bool rolledBack() {
  const esp_partition_t *invalid = esp_ota_get_last_invalid_partition();
  return invalid != nullptr;
}

bool pending() {
  return onProbation;
}

}  // namespace ota
