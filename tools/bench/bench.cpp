// PC bench: feed an 8 kHz mono s16le file through BpmDetector, the way the firmware does.
// Usage: bench <file.raw> [listed BPM, 0 = unknown] [-v]     (-v: print BPM every 0.25 s)
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "bpm_detector.h"

static const int FS = 8000;
static const float CENTER = 1885;  // ESP32 idle raw reading
static const float PEAK = 300;     // track peak in ADC counts (measured: music is 9-22% of full scale)
static const float SILENCE = 25;   // same as main.cpp
static const float NOISE = 11;     // idle noise RMS on the board, ADC counts

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: %s <file.raw> [listed bpm] [-v]\n", argv[0]);
    return 1;
  }
  float listed = argc > 2 ? std::atof(argv[2]) : 0;
  bool verbose = argc > 3 && std::strcmp(argv[3], "-v") == 0;

  FILE* f = std::fopen(argv[1], "rb");
  if (!f) {
    std::perror(argv[1]);
    return 1;
  }
  std::vector<int16_t> s;
  int16_t buf[4096];
  for (size_t n; (n = std::fread(buf, 2, 4096, f)) > 0;) s.insert(s.end(), buf, buf + n);
  std::fclose(f);

  int peak = 1;
  for (int16_t v : s) peak = std::max(peak, std::abs((int)v));

  BpmDetector d(FS);
  d.setSilenceRms(SILENCE);

  std::vector<float> locked;  // BPM at each update where there was a lock
  float firstLock = -1;
  int updates = 0, near = 0;
  int prev1 = CENTER, prev2 = CENTER;
  for (size_t i = 0; i < s.size(); i++) {
    float noise = -6;  // sum of 12 uniform numbers: close to Gaussian, variance 1
    for (int k = 0; k < 12; k++) noise += std::rand() / (float)RAND_MAX;
    int r = (int)std::lround(CENTER + s[i] * PEAK / peak + NOISE * noise);
    int raw = std::max(std::min(r, prev1), std::min(std::max(r, prev1), prev2));  // median of 3
    prev2 = prev1;
    prev1 = r;
    d.addSample(raw);

    if (i % (FS / 4) == FS / 4 - 1) {  // same rate as the firmware
      d.update();
      updates++;
      float t = (i + 1) / (float)FS;
      if (verbose) std::printf("%6.1f s  %6.1f  conf %.2f%s\n", t, d.bpm(), d.confidence(), d.holding() ? "  hold" : "");
      if (d.bpm() > 0) {
        if (firstLock < 0) firstLock = t;
        locked.push_back(d.bpm());
        if (listed > 0 && std::fabs(d.bpm() - listed) <= 0.02f * listed) near++;
      }
    }
  }

  if (locked.empty()) {
    std::printf("no lock (%.0f s of audio)\n", s.size() / (float)FS);
    return 0;
  }
  std::sort(locked.begin(), locked.end());
  size_t n = locked.size();
  std::printf("lock %4.1f s | locked %3d%% | median %6.1f | 5-95%% %6.1f-%6.1f", firstLock, (int)(100 * n / updates),
              locked[n / 2], locked[n / 20], locked[n * 19 / 20]);
  if (listed > 0) std::printf(" | listed %.0f, within 2%%: %3d%%", listed, (int)(100 * near / n));
  std::printf("\n");
  return 0;
}
