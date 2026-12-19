#include "touch.h"

#include <Arduino.h>
#include <Wire.h>

#include "config.h"
#include "pins.h"

namespace {

constexpr uint8_t I2C_ADDR = 0x15;
constexpr uint8_t REG_FINGER_COUNT = 0x02;  // danach X hi/lo, Y hi/lo
constexpr uint8_t REG_DIS_AUTO_SLEEP = 0xFE;
constexpr uint32_t POLL_INTERVAL_MS = 20;

bool available = false;
uint32_t lastPoll = 0;

bool touching = false;
int16_t startX = 0, startY = 0;
int16_t lastX = 0, lastY = 0;
uint32_t touchStart = 0;
bool longReported = false;  // Langdruck schon gemeldet: beim Loslassen nichts mehr

bool writeReg(uint8_t reg, uint8_t value) {
  Wire1.beginTransmission(I2C_ADDR);
  Wire1.write(reg);
  Wire1.write(value);
  return Wire1.endTransmission() == 0;
}

// Liest Fingeranzahl und Position; false bei I2C-Fehler
bool readPoint(uint8_t &fingers, int16_t &x, int16_t &y) {
  Wire1.beginTransmission(I2C_ADDR);
  Wire1.write(REG_FINGER_COUNT);
  if (Wire1.endTransmission(false) != 0) return false;
  if (Wire1.requestFrom(I2C_ADDR, (uint8_t)5) != 5) return false;
  uint8_t b[5];
  for (uint8_t &v : b) v = Wire1.read();
  fingers = b[0] & 0x0F;
  x = ((b[1] & 0x0F) << 8) | b[2];
  y = ((b[3] & 0x0F) << 8) | b[4];
  return true;
}

touch::Gesture classify() {
  const int dx = lastX - startX;
  const int dy = lastY - startY;
  const int adx = abs(dx);
  const int ady = abs(dy);
  const int minDist = config::TOUCH_SWIPE_MIN_PX;

  if (adx >= minDist && adx > ady) {
    return dx < 0 ? touch::Gesture::SwipeLeft : touch::Gesture::SwipeRight;
  }
  if (ady >= minDist && ady > adx) {
    return dy < 0 ? touch::Gesture::SwipeUp : touch::Gesture::SwipeDown;
  }
  if (millis() - touchStart <= config::TOUCH_TAP_MAX_MS) {
    return touch::Gesture::Tap;
  }
  return touch::Gesture::None;  // langes Halten ohne Bewegung: ignorieren
}

}  // namespace

namespace touch {

bool begin() {
  // Reset-Sequenz wie im Elecrow-Beispiel
  pinMode(PIN_TP_INT, OUTPUT);
  digitalWrite(PIN_TP_INT, HIGH);
  delay(1);
  digitalWrite(PIN_TP_INT, LOW);
  delay(1);
  pinMode(PIN_TP_INT, INPUT);

  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, LOW);
  delay(10);
  digitalWrite(PIN_TP_RST, HIGH);
  delay(300);

  Wire1.begin(PIN_TP_SDA, PIN_TP_SCL, 400000);
  // Auto-Sleep abschalten, sonst antwortet der Chip ohne Beruehrung nicht auf I2C
  available = writeReg(REG_DIS_AUTO_SLEEP, 0xFF);
  return available;
}

Gesture update() {
  if (!available) return Gesture::None;
  const uint32_t now = millis();
  if (now - lastPoll < POLL_INTERVAL_MS) return Gesture::None;
  lastPoll = now;

  uint8_t fingers;
  int16_t x, y;
  if (!readPoint(fingers, x, y)) return Gesture::None;

  if (fingers > 0) {
    if (!touching) {
      touching = true;
      longReported = false;
      touchStart = now;
      startX = x;
      startY = y;
    }
    lastX = x;
    lastY = y;
    // lange gehalten, ohne zu wischen: sofort melden (Rueckmeldung, solange der Finger noch liegt)
    const bool still = abs(x - startX) < config::TOUCH_SWIPE_MIN_PX / 2 && abs(y - startY) < config::TOUCH_SWIPE_MIN_PX / 2;
    if (!longReported && still && now - touchStart >= config::TOUCH_LONG_MS) {
      longReported = true;
      return Gesture::LongPress;
    }
    return Gesture::None;
  }

  if (touching) {  // gerade losgelassen
    touching = false;
    if (longReported) return Gesture::None;
    return classify();
  }
  return Gesture::None;
}

bool point(int16_t &x, int16_t &y) {
  x = lastX;
  y = lastY;
  return touching;
}

}  // namespace touch
