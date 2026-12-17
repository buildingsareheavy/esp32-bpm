// OLED screen: BPM, live waveform, input level. Drawn from its own task on core 0.
#pragma once
#include <stdint.h>

const int WAVE_COLS = 128;  // one column per 20 ms -> 2.56 s on screen

struct Status {
  float bpm = 0;          // 0 = no lock
  float guess = 0;        // early, unconfirmed tempo (only while bpm is 0)
  bool holding = false;   // no clear beat right now; showing the last BPM
  uint32_t lastBeatMs = 0;
  float tapBpm = 0;            // tapped tempo; 0 = automatic
  int rangeMin = 80, rangeMax = 180;
  uint32_t showRangeUntil = 0;  // show the range instead of the BPM until then
  uint8_t levelPct = 0;   // peak input vs. ADC headroom, 0-100
  bool clipping = false;  // input hit the ADC limits in the last second
  int16_t lo[WAVE_COLS] = {}, hi[WAVE_COLS] = {};  // waveform min/max per column, raw counts from center
  uint8_t head = 0;       // next column to write (= oldest)
};

void displayBegin();
void displayDraw(const Status& s, uint32_t nowMs);
