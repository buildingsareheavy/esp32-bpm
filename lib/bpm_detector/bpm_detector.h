// BPM detector. Plain C++, no Arduino includes, so it can be reused on other boards (Teensy 4.1).
//
// How it works:
//   1. Remove DC and keep the bass (kick drums) with a 150 Hz low-pass.
//   2. Follow the bass loudness with a smooth 10 Hz envelope; sample its log every 5 ms.
//   3. Onset strength = how much louder it just got (rises only).
//   4. update(): find the delay at which the last ~8 s of onsets best repeats itself
//      (autocorrelation). That delay is one beat. Refine it using the repeats at 2-8 beats.
//   5. Smooth the result and only switch tempo when several estimates agree.
//   6. While locked, find where in the beat the kicks land, and predict the next beats.
#pragma once

#include <cmath>

class BpmDetector {
public:
  explicit BpmDetector(float sampleRate, float minBpm = 80, float maxBpm = 180);

  // Call once per sample, at sampleRate. Any unit; DC is removed.
  void addSample(float x);

  // Call about twice a second. Re-estimates the tempo. Returns true if bpm() changed.
  bool update();

  float bpm() const { return bpm_; }                // 0 = not locked
  bool holding() const { return bpm_ > 0 && misses_ > 0; }  // no clear beat now; showing the last BPM
  float confidence() const { return confidence_; }  // 0..1, last estimate's strength
  bool beat();  // true once per beat while locked, in time with the kicks (for a beat indicator)
  float bassRms() const { return std::sqrt(energyAvg_); }  // current bass loudness (input units)

  // Signals quieter than this (RMS of the bass, input units) count as silence.
  void setSilenceRms(float rms) { silenceRms_ = rms; }

  static constexpr int kFrames = 1536;  // onset history: 1536 x 5 ms = 7.7 s

private:
  void addFrame(float energy);
  float ac(int lag) const;
  float peakNear(int lag, float* value) const;
  float estimate(float* confidence);
  void alignBeats();

  float frameRate_;
  int hop_, lagMin_, lagMax_;
  float minBpm_, maxBpm_;

  // filters
  float dcX_ = 0, dcY_ = 0;
  float b0_, b1_, b2_, a1_, a2_, z1_ = 0, z2_ = 0;

  // framing
  int hopCount_ = 0;
  float envK_, env1_ = 0, env2_ = 0;  // 2-pole 10 Hz envelope of bass energy
  float prevLog_ = 0;
  float energyAvg_ = 0;
  float silenceRms_ = 0;

  // onsets
  float onset_[kFrames] = {};
  float work_[kFrames] = {};
  float acCache_[kFrames / 2 + 8] = {};  // autocorrelation by lag, valid when acValid_ is set
  bool acValid_[kFrames / 2 + 8] = {};
  int pos_ = 0, count_ = 0, workN_ = 0;
  long frameCount_ = 0;
  double nextBeat_ = 0;  // frame number of the next predicted beat
  bool beat_ = false;

  // result
  float bpm_ = 0, confidence_ = 0;
  float candidate_ = 0;
  int candidateCount_ = 0, misses_ = 0;
};
