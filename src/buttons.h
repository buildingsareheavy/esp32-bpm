// Two push buttons to GND (internal pull-ups): BPM range and tap tempo.
#pragma once
#include <stdint.h>

const int RANGE_PIN = 25;
const int TAP_PIN = 26;

struct Controls {
  int range = 0;       // index into RANGES
  float tapBpm = 0;    // 0 = automatic
  uint32_t tapMs = 0;  // time of the last tap, for the beat dot
};

struct Range {
  int min, max;
};
const Range RANGES[] = {{80, 180}, {70, 139}, {91, 180}};  // RANGE button cycles through these

void buttonsBegin();

// Call about every millisecond. Returns true if the range changed.
// TAP: 4 or more taps set the tempo; hold for 1 s to go back to automatic.
bool buttonsPoll(Controls& c, uint32_t nowMs);
