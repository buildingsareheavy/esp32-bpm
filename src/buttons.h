// Two push buttons to GND (internal pull-ups): BPM range and tap tempo.
#pragma once
#include <stdint.h>

const int RANGE_PIN = 25;
const int TAP_PIN = 26;

struct Controls {
  int range = 0;       // index into RANGES
  float tapBpm = 0;    // tapped tempo, shown next to the detected one; 0 = none
  uint32_t tapMs = 0;  // time of the last tap
  int taps = 0;        // taps in the current count
};

struct Range {
  int min, max;
};
// RANGE button cycles through these. The first is AUTO, the default: 80-180, with faster or slower
// patterns folded into it. The others are two of rekordbox's analysis ranges.
const Range RANGES[] = {{80, 180}, {58, 115}, {98, 195}};

void buttonsBegin();

// Call about every millisecond. Returns true if the range changed.
// TAP: 4 or more taps set the tapped tempo; hold for 0.7 s to clear it.
bool buttonsPoll(Controls& c, uint32_t nowMs);
