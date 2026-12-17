// PC tests for BpmDetector: synthetic tracks of known tempo. Run: pio test -e native
#include <unity.h>

#include <cmath>
#include <cstdio>
#include <random>

#include "bpm_detector.h"

static const float FS = 8000;
static const float CENTER = 1885;  // ESP32 idle raw reading
static std::mt19937 rng(1);

void setUp() {}
void tearDown() {}

// Kick on every beat (decaying 55 Hz sine), optional off-beat hi-hats and off-beat bass notes
// (house style), plus ADC noise.
static void play(BpmDetector& d, float bpm, float seconds, float amp, bool busy = true) {
  std::normal_distribution<float> noise(0, 8);
  float beat = 60 / bpm;
  int n = (int)(seconds * FS);
  for (int i = 0; i < n; i++) {
    float t = i / FS;
    float k = std::fmod(t, beat);
    float x = amp * std::sin(2 * 3.14159f * 55 * k) * std::exp(-k / 0.08f);
    if (busy) {
      float h = std::fmod(t + beat / 2, beat);
      x += 0.6f * amp * noise(rng) / 8 * std::exp(-h / 0.01f);  // hi-hat
      x += 0.5f * amp * std::sin(2 * 3.14159f * 45 * h) * std::exp(-h / 0.12f);  // bass note
    }
    d.addSample(CENTER + x + noise(rng));
    if (i % 2000 == 1999) d.update();  // four times a second, like the firmware
  }
}

static void silence(BpmDetector& d, float seconds, float noiseLevel) {
  std::normal_distribution<float> noise(0, noiseLevel);
  int n = (int)(seconds * FS);
  for (int i = 0; i < n; i++) {
    d.addSample(CENTER + noise(rng));
    if (i % 2000 == 1999) d.update();
  }
}

static void expectTempo(float bpm, float amp = 400) {
  BpmDetector d(FS);
  play(d, bpm, 10, amp);
  char msg[64];
  snprintf(msg, sizeof msg, "target %.1f, got %.2f (conf %.2f)", bpm, d.bpm(), d.confidence());
  TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.5f, bpm, d.bpm(), msg);
}

void test_120() { expectTempo(120); }
void test_124() { expectTempo(124); }
void test_128() { expectTempo(128); }
void test_140() { expectTempo(140); }
void test_174() { expectTempo(174); }
void test_85() { expectTempo(85); }
void test_quiet_input() { expectTempo(128, 30); }

void test_silence_reads_zero() {
  BpmDetector d(FS);
  silence(d, 10, 0);
  TEST_ASSERT_EQUAL_FLOAT(0, d.bpm());
}

void test_noise_reads_zero() {
  BpmDetector d(FS);
  d.setSilenceRms(5);
  silence(d, 10, 8);
  TEST_ASSERT_EQUAL_FLOAT(0, d.bpm());
}

void test_follows_tempo_change() {
  BpmDetector d(FS);
  play(d, 120, 10, 400);
  play(d, 128, 10, 400);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 128, d.bpm());
}

void test_unlocks_when_music_stops() {
  BpmDetector d(FS);
  d.setSilenceRms(25);  // same as the firmware
  play(d, 128, 10, 400);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 128, d.bpm());
  silence(d, 6, 8);
  TEST_ASSERT_EQUAL_FLOAT(0, d.bpm());
}

void test_holds_bpm_through_breakdown() {
  BpmDetector d(FS);
  d.setSilenceRms(5);
  play(d, 128, 10, 400);
  silence(d, 9, 60);  // loud but no kick
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 128, d.bpm());
  TEST_ASSERT_TRUE(d.holding());
}

// No kick or bass at all, only short mid-range hits (like a snare): the mid band must carry it.
void test_locks_without_bass() {
  BpmDetector d(FS);
  std::normal_distribution<float> noise(0, 8);
  float beat = 60.0f / 100;
  for (int i = 0; i < 15 * FS; i++) {
    float k = std::fmod(i / FS, beat);
    d.addSample(CENTER + 200 * std::sin(2 * 3.14159f * 600 * k) * std::exp(-k / 0.05f) + noise(rng));
    if (i % 2000 == 1999) d.update();
  }
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 100, d.bpm());
}

// A few seconds of a rhythm at 4/5 of the tempo (as in the "Levels" breakdown) must not move it.
void test_ignores_short_related_tempo() {
  BpmDetector d(FS);
  play(d, 125, 10, 400);
  play(d, 100, 6, 400);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 125, d.bpm());
  play(d, 100, 14, 400);  // it stays: a real change after all
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 100, d.bpm());
}

// Music starting after silence is a huge jump in level; it must not delay the first lock.
void test_locks_quickly_after_silence() {
  BpmDetector d(FS);
  d.setSilenceRms(25);
  silence(d, 5, 8);
  play(d, 128, 4, 400);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 128, d.bpm());
}

// A strong repeat just below the range (79 = half of 158) must be found and doubled.
void test_doubles_tempo_just_below_range() {
  BpmDetector d(FS);
  play(d, 79, 12, 400, false);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 158, d.bpm());
}

// The unconfirmed guess must show up before the lock, and go away once locked or silent.
void test_guess_comes_before_lock() {
  BpmDetector d(FS);
  d.setSilenceRms(25);
  silence(d, 3, 8);
  std::normal_distribution<float> noise(0, 8);
  int guessAt = -1, lockAt = -1;
  for (int i = 0; i < 6 * FS; i++) {
    float k = std::fmod(i / FS, 60.0f / 128);
    d.addSample(CENTER + 400 * std::sin(2 * 3.14159f * 55 * k) * std::exp(-k / 0.08f) + noise(rng));
    if (i % 2000 != 1999) continue;
    d.update();
    if (guessAt < 0 && d.guess() > 0) guessAt = i;
    if (lockAt < 0 && d.bpm() > 0) lockAt = i;
  }
  TEST_ASSERT_TRUE(guessAt >= 0 && lockAt > guessAt);
  TEST_ASSERT_EQUAL_FLOAT(0, d.guess());
}

void test_range_change() {
  BpmDetector d(FS);
  play(d, 174, 12, 400);
  d.setRange(70, 139);
  TEST_ASSERT_EQUAL_FLOAT(0, d.bpm());
  play(d, 174, 4, 400);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 87, d.bpm());
  d.setRange(91, 180);
  play(d, 174, 4, 400);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 174, d.bpm());
}

// Once locked, beat() fires once per beat, shortly after each kick starts.
void test_beat_flag_follows_kicks() {
  BpmDetector d(FS);
  std::normal_distribution<float> noise(0, 8);
  int beats = 0, late = 0;
  for (int i = 0; i < 16 * FS; i++) {  // 16 s at 120 BPM; count the last 6 s = 12 beats
    float k = std::fmod(i / FS, 0.5f);
    d.addSample(CENTER + 400 * std::sin(2 * 3.14159f * 55 * k) * std::exp(-k / 0.08f) + noise(rng));
    if (i % 2000 == 1999) d.update();
    if (d.beat() && i >= 10 * FS) {
      beats++;
      if (k > 0.06f) late++;  // more than 60 ms after the kick
    }
  }
  TEST_ASSERT_INT_WITHIN(1, 12, beats);
  TEST_ASSERT_EQUAL_INT(0, late);
}

void test_no_beats_in_silence() {
  BpmDetector d(FS);
  d.setSilenceRms(5);
  std::normal_distribution<float> noise(0, 8);
  int beats = 0;
  for (int i = 0; i < 10 * FS; i++) {
    d.addSample(CENTER + noise(rng));
    if (i % 2000 == 1999) d.update();
    if (d.beat()) beats++;
  }
  TEST_ASSERT_EQUAL_INT(0, beats);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_120);
  RUN_TEST(test_124);
  RUN_TEST(test_128);
  RUN_TEST(test_140);
  RUN_TEST(test_174);
  RUN_TEST(test_85);
  RUN_TEST(test_quiet_input);
  RUN_TEST(test_silence_reads_zero);
  RUN_TEST(test_noise_reads_zero);
  RUN_TEST(test_follows_tempo_change);
  RUN_TEST(test_unlocks_when_music_stops);
  RUN_TEST(test_holds_bpm_through_breakdown);
  RUN_TEST(test_locks_without_bass);
  RUN_TEST(test_locks_quickly_after_silence);
  RUN_TEST(test_doubles_tempo_just_below_range);
  RUN_TEST(test_ignores_short_related_tempo);
  RUN_TEST(test_guess_comes_before_lock);
  RUN_TEST(test_range_change);
  RUN_TEST(test_beat_flag_follows_kicks);
  RUN_TEST(test_no_beats_in_silence);
  return UNITY_END();
}
