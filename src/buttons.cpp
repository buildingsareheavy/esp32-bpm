#include "buttons.h"

#include <Arduino.h>

namespace {
const uint32_t DEBOUNCE_MS = 30;  // a contact must be steady this long to count
const uint32_t HOLD_MS = 700;
const uint32_t TAP_TIMEOUT_MS = 2000;  // a longer pause starts a new count

struct Button {
  int pin;
  bool down = false, raw = false;
  uint32_t changedMs = 0, downMs = 0;

  // true once, when the button has just been pressed
  bool pressed(uint32_t now) {
    bool r = digitalRead(pin) == LOW;
    if (r != raw) {
      raw = r;
      changedMs = now;
    }
    if (raw == down || now - changedMs < DEBOUNCE_MS) return false;
    down = raw;
    if (down) downMs = changedMs;
    return down;
  }
};

Button rangeButton{RANGE_PIN}, tapButton{TAP_PIN};
uint32_t firstTap = 0;
}  // namespace

void buttonsBegin() {
  pinMode(RANGE_PIN, INPUT_PULLUP);
  pinMode(TAP_PIN, INPUT_PULLUP);
}

bool buttonsPoll(Controls& c, uint32_t now) {
  if (tapButton.pressed(now)) {
    if (c.taps == 0 || tapButton.downMs - c.tapMs > TAP_TIMEOUT_MS) {
      c.taps = 0;
      firstTap = tapButton.downMs;
    }
    c.taps++;
    c.tapMs = tapButton.downMs;
    if (c.taps >= 4) c.tapBpm = 60000.0f * (c.taps - 1) / (c.tapMs - firstTap);
  }
  if (tapButton.down && now - tapButton.downMs >= HOLD_MS) {
    c.tapBpm = 0;
    c.taps = 0;
  }

  if (rangeButton.pressed(now)) {
    c.range = (c.range + 1) % (sizeof RANGES / sizeof RANGES[0]);
    return true;
  }
  return false;
}
