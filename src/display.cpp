#include "display.h"

#include <U8g2lib.h>

// Layout (128 x 64):
//   y 0-23   BPM (big) | "BPM" label + beat dot
//   y 26-53  waveform, last 2.56 s, newest on the right (auto-scaled)
//   y 56-63  input level bar + percentage or CLIP

static U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

void displayBegin() {
  u8g2.setI2CAddress(0x3C * 2);
  u8g2.setBusClock(400000);
  u8g2.begin();
  u8g2.setContrast(255);
}

void displayDraw(const Status& s, uint32_t nowMs) {
  char buf[8];
  u8g2.clearBuffer();

  // BPM: solid = locked (or tapped). Faint and blinking = not confirmed: an early guess, or
  // the last value while there is no clear beat.
  char big[12];
  bool faint = false;
  if (nowMs < s.showRangeUntil) snprintf(big, sizeof big, "%d-%d", s.rangeMin, s.rangeMax);
  else if (s.tapBpm > 0) snprintf(big, sizeof big, "%.1f", s.tapBpm);
  else if (s.bpm > 0) {
    snprintf(big, sizeof big, "%.1f", s.bpm);
    faint = s.holding;
  } else if (s.guess > 0) {
    snprintf(big, sizeof big, "%.1f", s.guess);
    faint = true;
  } else snprintf(big, sizeof big, "---");
  if (!faint || (nowMs / 300) % 2 == 0) {
    u8g2.setFont(u8g2_font_logisoso22_tn);
    u8g2.drawStr(0, 23, big);
    if (faint) {  // the screen is 1-bit, so "faint" = erase every other pixel
      u8g2.setDrawColor(0);
      for (int y = 0; y < 24; y++)
        for (int x = y & 1; x < 100; x += 2) u8g2.drawPixel(x, y);
      u8g2.setDrawColor(1);
    }
  }
  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.drawStr(105, 9, s.tapBpm > 0 ? "TAP" : "BPM");
  if (nowMs - s.lastBeatMs < 100) u8g2.drawDisc(113, 17, 4);

  // waveform
  const int top = 26, half = 13, mid = top + half;
  int peak = 60;  // smallest full-scale, so ADC noise stays flat
  for (int i = 0; i < WAVE_COLS; i++) {
    if (-s.lo[i] > peak) peak = -s.lo[i];
    if (s.hi[i] > peak) peak = s.hi[i];
  }
  for (int x = 0; x < WAVE_COLS; x++) {
    int i = (s.head + x) % WAVE_COLS;
    int y1 = mid - s.hi[i] * half / peak;
    int y2 = mid - s.lo[i] * half / peak;
    u8g2.drawVLine(x, y1, y2 - y1 + 1);
  }

  // input level: aim for roughly 30-70%. The bar is live; the number is the highest level of
  // the last second, so it can be read.
  static uint8_t shownPct = 0, peakPct = 0;
  static uint32_t shownAt = 0;
  if (s.levelPct > peakPct) peakPct = s.levelPct;
  if (nowMs - shownAt >= 1000) {
    shownPct = peakPct;
    peakPct = 0;
    shownAt = nowMs;
  }

  u8g2.setFont(u8g2_font_5x7_tr);
  u8g2.drawStr(0, 63, "IN");
  u8g2.drawFrame(12, 57, 82, 7);
  u8g2.drawBox(13, 58, s.levelPct * 80 / 100, 5);
  u8g2.drawVLine(12 + 82 * 70 / 100, 55, 2);  // 70% tick
  if (s.clipping) {
    if ((nowMs / 250) % 2 == 0) u8g2.drawStr(100, 63, "CLIP");
  } else {
    snprintf(buf, sizeof buf, "%d%%", shownPct);
    u8g2.drawStr(100, 63, buf);
  }

  u8g2.sendBuffer();
}
