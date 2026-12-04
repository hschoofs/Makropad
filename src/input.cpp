#include "input.h"

#include <soc/gpio_reg.h>

#include "config.h"
#include "pins.h"

namespace {

// ---------- Ereignis-Warteschlange (Ringpuffer) ----------
constexpr uint8_t QUEUE_SIZE = 16;
InputEvent queue[QUEUE_SIZE];
uint8_t qHead = 0;
uint8_t qTail = 0;

void push(InputEventType type, int8_t delta = 0) {
  const uint8_t nextHead = (qHead + 1) % QUEUE_SIZE;
  if (nextHead == qTail) {
    return;  // voll: Ereignis verwerfen
  }
  queue[qHead] = {type, delta};
  qHead = nextHead;
}

// ---------- Drehgeber (Interrupt, Quadratur-Zustandstabelle) ----------
// Beide Encoder-Pins liegen >= GPIO32 -> direkt aus GPIO_IN1_REG lesen (ISR-sicher, schnell)
static_assert(PIN_ENCODER_A >= 32 && PIN_ENCODER_B >= 32, "Encoder-Pins muessen >= 32 sein");

// Index = (alter Zustand << 2) | neuer Zustand; ungueltige Spruenge (Prellen) zaehlen 0
const int8_t QUAD_TABLE[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

volatile int32_t isrSteps = 0;
volatile uint8_t isrLastAB = 0;
portMUX_TYPE encMux = portMUX_INITIALIZER_UNLOCKED;

inline uint8_t IRAM_ATTR readAB() {
  const uint32_t in = REG_READ(GPIO_IN1_REG);
  const uint8_t a = (in >> (PIN_ENCODER_A - 32)) & 1;
  const uint8_t b = (in >> (PIN_ENCODER_B - 32)) & 1;
  return (a << 1) | b;
}

void IRAM_ATTR onEncoderChange() {
  const uint8_t ab = readAB();
  portENTER_CRITICAL_ISR(&encMux);
  isrSteps += QUAD_TABLE[(isrLastAB << 2) | ab];
  isrLastAB = ab;
  portEXIT_CRITICAL_ISR(&encMux);
}

int32_t stepAccu = 0;

void updateEncoder() {
  portENTER_CRITICAL(&encMux);
  const int32_t steps = isrSteps;
  isrSteps = 0;
  portEXIT_CRITICAL(&encMux);

  stepAccu += config::ENCODER_REVERSE ? -steps : steps;
  while (stepAccu >= config::ENCODER_STEPS_PER_DETENT) {
    stepAccu -= config::ENCODER_STEPS_PER_DETENT;
    push(InputEventType::Rotate, +1);
  }
  while (stepAccu <= -config::ENCODER_STEPS_PER_DETENT) {
    stepAccu += config::ENCODER_STEPS_PER_DETENT;
    push(InputEventType::Rotate, -1);
  }
}

// ---------- Taster (Entprellung + Klick/Doppelklick/Langdruck) ----------
bool rawLast = false;
uint32_t rawChangedAt = 0;
bool stable = false;  // entprellter Zustand, true = gedrueckt
uint32_t pressedAt = 0;
uint32_t releasedAt = 0;
uint8_t clickCount = 0;
bool longFired = false;

void updateButton() {
  const uint32_t now = millis();
  const bool raw = input::buttonRawPressed();

  if (raw != rawLast) {
    rawLast = raw;
    rawChangedAt = now;
  }

  if (raw != stable && now - rawChangedAt >= config::BUTTON_DEBOUNCE_MS) {
    stable = raw;
    if (stable) {  // gedrueckt
      pressedAt = now;
      longFired = false;
    } else if (!longFired) {  // losgelassen (nach kurzem Druck)
      releasedAt = now;
      if (++clickCount >= 2) {
        push(InputEventType::DoubleClick);
        clickCount = 0;
      }
    }
  }

  // Langer Druck: sofort ausloesen, sobald die Zeit erreicht ist
  if (stable && !longFired && now - pressedAt >= config::LONG_PRESS_MS) {
    longFired = true;
    clickCount = 0;
    push(InputEventType::LongPress);
  }

  // Einfacher Klick: erst nach Ablauf der Doppelklick-Wartezeit
  if (!stable && clickCount == 1 && now - releasedAt >= config::DOUBLE_CLICK_GAP_MS) {
    clickCount = 0;
    push(InputEventType::Click);
  }
}

}  // namespace

namespace input {

void begin() {
  pinMode(PIN_ENCODER_A, INPUT_PULLUP);
  pinMode(PIN_ENCODER_B, INPUT_PULLUP);
  pinMode(PIN_ENCODER_SW, INPUT_PULLUP);

  isrLastAB = readAB();
  attachInterrupt(digitalPinToInterrupt(PIN_ENCODER_A), onEncoderChange, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENCODER_B), onEncoderChange, CHANGE);

  rawLast = stable = buttonRawPressed();
}

void update() {
  updateEncoder();
  updateButton();
}

bool next(InputEvent &ev) {
  if (qTail == qHead) {
    return false;
  }
  ev = queue[qTail];
  qTail = (qTail + 1) % QUEUE_SIZE;
  return true;
}

bool buttonRawPressed() {
  return digitalRead(PIN_ENCODER_SW) == LOW;  // Taster schaltet gegen GND
}

}  // namespace input
