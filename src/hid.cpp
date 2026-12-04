#include "hid.h"

#include <USB.h>
#include <USBHIDConsumerControl.h>

namespace {

USBHIDConsumerControl consumer;

void tap(uint16_t usage) {
  consumer.press(usage);
  consumer.release();
}

}  // namespace

namespace hid {

void begin() {
  consumer.begin();
  USB.begin();
}

bool connected() {
  return (bool)USB;
}

void volume(int steps) {
  const uint16_t usage = steps > 0 ? CONSUMER_CONTROL_VOLUME_INCREMENT : CONSUMER_CONTROL_VOLUME_DECREMENT;
  for (int i = abs(steps); i > 0; --i) {
    tap(usage);
  }
}

void mute() {
  tap(CONSUMER_CONTROL_MUTE);
}

void playPause() {
  tap(CONSUMER_CONTROL_PLAY_PAUSE);
}

void nextTrack() {
  tap(CONSUMER_CONTROL_SCAN_NEXT);
}

}  // namespace hid
