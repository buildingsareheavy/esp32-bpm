// BPM detector. Plain C++, no Arduino includes, so it can be reused on other boards (Teensy 4.1).
//
// How it works:
//   1. Remove DC and split into three bands: bass (kick, below 150 Hz), mid (~200-1200 Hz:
//      snare, chords, vocals) and high (above ~2 kHz: hi-hats, claps).
//   2. Follow each band's loudness with a smooth envelope; sample its log every 5 ms.
//   3. Onset strength = how much louder it just got (rises only), bass + weighted mid and high.
//   4. update(): keep only the onsets that stand out from their surroundings, smooth them,
//      then find the delay at which the last ~8 s of onsets best repeats itself
//      (autocorrelation). That delay is one beat. Refine it using the repeats at 2-8 beats.
//   5. Smooth the result and only switch tempo when several estimates agree.
//   6. While locked, find where in the beat the kicks (bass onsets only) land, and predict the next beats.
#pragma once

#include <atomic>
#include <cmath>

class BpmDetector {
public:
  explicit BpmDetector(float sampleRate, float minBpm = 80, float maxBpm = 180);

  // Change the tempo range. Drops the lock but keeps the history, so it re-locks quickly.
  // Don't call while process() is running.
  void setRange(float minBpm, float maxBpm);

  // Call once per sample, at sampleRate. Any unit; DC is removed.
  void addSample(float x);

  // Call about four times a second (the hold times in the .cpp assume this). Re-estimates the tempo. Returns true if bpm() changed.
  bool update() {
    snapshot();
    return process();
  }

  // The same in two steps, for when the estimate (slow) runs on another thread than
  // addSample(): call snapshot() (fast) on the addSample() thread, then process() elsewhere.
  // Don't call snapshot() again until process() has returned.
  void snapshot();
  bool process();

  float bpm() const { return bpm_; }                // 0 = not locked
  float guess() const { return bpm_ > 0 ? 0 : guess_; }  // last unconfirmed tempo while not locked
  bool holding() const { return bpm_ > 0 && misses_ > 0; }  // no clear beat now; showing the last BPM
  float confidence() const { return confidence_; }  // 0..1, last estimate's strength
  bool beat();  // true once per beat while locked, in time with the kicks (for a beat indicator)
  float bassRms() const { return std::sqrt(energyAvg_); }  // current bass loudness (input units)

  // Signals quieter than this (RMS of the whole signal, input units) count as silence.
  void setSilenceRms(float rms) { silenceRms_ = rms; }

  static constexpr int kFrames = 1536;  // onset history: 1536 x 5 ms = 7.7 s

private:
  void addFrame(float energy);
  float ac(int lag) const;
  float peakNear(int lag, float* value) const;
  float estimate(float* confidence);
  void alignBeats();

  float frameRate_;
  int hop_, lagMin_, lagMax_, lagSlow_;  // lagSlow_: longest delay searched
  float minBpm_, maxBpm_;

  // filters
  float dcX_ = 0, dcY_ = 0;
  float b0_, b1_, b2_, a1_, a2_, z1_ = 0, z2_ = 0;

  // mid and high bands
  float midHpK_, midLpK_, highA_;
  float midLow_ = 0, mid_ = 0, highX_ = 0, high_ = 0;
  float midEnv_ = 0, highEnv_ = 0, prevMidLog_ = 0, prevHighLog_ = 0;
  float fullSum_ = 0, fullAvg_ = 0;  // whole-signal energy, for the silence check

  // framing
  int hopCount_ = 0;
  float envK_, env1_ = 0, env2_ = 0;  // 2-pole 10 Hz envelope of bass energy
  float prevLog_ = 0;
  float energyAvg_ = 0;
  float silenceRms_ = 0;

  // onsets
  float onset_[kFrames] = {};      // all bands, for the tempo
  float bassOnset_[kFrames] = {};  // bass only, for the beat position
  float work_[kFrames] = {};  // snapshot of the onsets, then cleaned up for the tempo
  float bassWork_[kFrames] = {};  // snapshot of the bass onsets
  float raw_[kFrames] = {};   // scratch for cleaning it up
  float acCache_[kFrames / 2 + 8] = {};  // autocorrelation by lag, valid when acValid_ is set
  bool acValid_[kFrames / 2 + 8] = {};
  int pos_ = 0, count_ = 0, workN_ = 0;
  int silentFrames_ = 0;
  long frameCount_ = 0;
  double nextBeat_ = 0;  // frame number of the next predicted beat
  int snapCount_ = 0;    // the snapshot: frames in it, the frame it was taken at, loudness
  long snapFrame_ = 0;
  float snapEnergy_ = 0;
  double alignedBeat_ = 0;                // new beat position from process()...
  std::atomic<bool> hasAligned_{false};  // ...waiting for addSample() to pick it up
  bool beat_ = false;

  // result
  float bpm_ = 0, confidence_ = 0, guess_ = 0;
  float candidate_ = 0;
  int candidateCount_ = 0, misses_ = 0;
  int agreed_ = 0;     // estimates that have confirmed the locked tempo
  float memory_ = 0;  // established tempo we lost the beat of; forgotten on silence
};
