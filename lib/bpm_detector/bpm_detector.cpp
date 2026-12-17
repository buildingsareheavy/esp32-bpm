#include "bpm_detector.h"

#include <cmath>

namespace {
const float kPi = 3.14159265f;
const float kMinConfidence = 0.35f;  // below this, an estimate is ignored (ESP32 idle noise reached 0.25, music ~0.6)
const float kAgree = 0.03f;         // estimates within 3% count as the same tempo
const int kMissesToUnlock = 16;     // ~8 s without a clear beat (e.g. a breakdown) -> "---"

bool close(float a, float b) { return std::fabs(a - b) <= kAgree * b; }
}  // namespace

BpmDetector::BpmDetector(float sampleRate, float minBpm, float maxBpm)
    : minBpm_(minBpm), maxBpm_(maxBpm) {
  hop_ = (int)(sampleRate * 0.005f + 0.5f);
  frameRate_ = sampleRate / hop_;
  lagMin_ = (int)std::floor(frameRate_ * 60 / maxBpm);
  lagMax_ = (int)std::ceil(frameRate_ * 60 / minBpm);

  // 150 Hz low-pass biquad (RBJ cookbook, Q = 0.707)
  float w0 = 2 * kPi * 150 / sampleRate;
  float alpha = std::sin(w0) / (2 * 0.7071f);
  float c = std::cos(w0);
  float a0 = 1 + alpha;
  b0_ = (1 - c) / 2 / a0;
  b1_ = (1 - c) / a0;
  b2_ = b0_;
  a1_ = -2 * c / a0;
  a2_ = (1 - alpha) / a0;

  envK_ = 1 - std::exp(-2 * kPi * 10 / sampleRate);  // 10 Hz envelope
}

void BpmDetector::addSample(float x) {
  // DC blocker (~6 Hz high-pass at 8 kHz)
  float y = x - dcX_ + 0.995f * dcY_;
  dcX_ = x;
  dcY_ = y;

  // bass low-pass
  float b = b0_ * y + z1_;
  z1_ = b1_ * y - a1_ * b + z2_;
  z2_ = b2_ * y - a2_ * b;

  // smooth envelope of bass energy
  env1_ += (b * b - env1_) * envK_;
  env2_ += (env1_ - env2_) * envK_;

  if (++hopCount_ == hop_) {
    hopCount_ = 0;
    addFrame(env2_);
  }
}

void BpmDetector::addFrame(float e) {
  energyAvg_ += (e - energyAvg_) * 0.02f;  // ~0.25 s average, for the silence check

  float l = std::log(e + 1.0f);
  float o = l > prevLog_ ? l - prevLog_ : 0;
  prevLog_ = l;

  onset_[pos_] = o;
  pos_ = (pos_ + 1) % kFrames;
  if (count_ < kFrames) count_++;

  // predicted beats, only while locked
  frameCount_++;
  if (bpm_ > 0 && frameCount_ >= nextBeat_) {
    beat_ = true;
    double period = 60 * frameRate_ / bpm_;
    while (nextBeat_ <= frameCount_) nextBeat_ += period;
  }
}

// Find the offset within one beat where onsets line up best over the last ~8 beats,
// then set the next predicted beat from it.
void BpmDetector::alignBeats() {
  double period = 60 * frameRate_ / bpm_;
  int p = (int)period;
  int bestOffset = 0;
  float bestScore = -1;
  for (int off = 0; off < p; off++) {
    float score = 0;
    for (int k = 0; k < 8; k++) {
      int back = off + (int)(k * period + 0.5);  // frames ago
      if (back >= count_) break;
      score += onset_[(pos_ - 1 - back + 2 * kFrames) % kFrames];
    }
    if (score > bestScore) {
      bestScore = score;
      bestOffset = off;
    }
  }
  nextBeat_ = (frameCount_ - 1 - bestOffset) + period;
  while (nextBeat_ <= frameCount_) nextBeat_ += period;
}

bool BpmDetector::beat() {
  bool b = beat_;
  beat_ = false;
  return b;
}

float BpmDetector::ac(int lag) const {
  const int slots = kFrames / 2 + 8;
  if (lag < slots && acValid_[lag]) return acCache_[lag];
  float s = 0;
  for (int i = lag; i < workN_; i++) s += work_[i] * work_[i - lag];
  s /= workN_;
  if (lag < slots) {
    const_cast<BpmDetector*>(this)->acCache_[lag] = s;
    const_cast<BpmDetector*>(this)->acValid_[lag] = true;
  }
  return s;
}

// Highest autocorrelation within +-2 frames of lag, with a fractional (parabolic) position.
float BpmDetector::peakNear(int lag, float* value) const {
  int best = lag;
  float bestVal = ac(lag);
  for (int l = lag - 2; l <= lag + 2; l++) {
    float v = ac(l);
    if (v > bestVal) {
      best = l;
      bestVal = v;
    }
  }
  float before = ac(best - 1), after = ac(best + 1);
  float denom = before - 2 * bestVal + after;
  *value = bestVal;
  return best + (denom < 0 ? 0.5f * (before - after) / denom : 0);
}

float BpmDetector::estimate(float* confidence) {
  *confidence = 0;
  const int n = count_;
  if (n < 512) return 0;  // need ~2.5 s of history

  // oldest-first copy, mean removed
  int start = (pos_ - n + kFrames) % kFrames;
  float mean = 0;
  for (int i = 0; i < n; i++) {
    work_[i] = onset_[(start + i) % kFrames];
    mean += work_[i];
  }
  mean /= n;
  for (int i = 0; i < n; i++) work_[i] -= mean;
  workN_ = n;
  for (bool& v : acValid_) v = false;

  float zero = ac(0);
  if (zero <= 0) return 0;

  // coarse: strongest local peak in the tempo range
  int best = 0;
  float bestVal = 0;
  float prev = ac(lagMin_ - 1), cur = ac(lagMin_);
  for (int lag = lagMin_; lag <= lagMax_; lag++) {
    float next = ac(lag + 1);
    if (cur > prev && cur >= next && cur > bestVal) {
      best = lag;
      bestVal = cur;
    }
    prev = cur;
    cur = next;
  }
  if (best == 0) return 0;
  *confidence = bestVal / zero;

  // fine: the same beat repeats at 2..8 beats; fit one lag through all of them
  float v;
  float lag = peakNear(best, &v);
  float num = lag, den = 1;
  for (int k = 2; k <= 8; k++) {
    int target = (int)(k * lag + 0.5f);
    if (target + 3 > n / 2) break;  // keep enough overlap
    float p = peakNear(target, &v);
    if (v < 0.5f * bestVal) break;
    num += k * p;
    den += k * k;
  }
  lag = num / den;

  float bpm = 60 * frameRate_ / lag;
  return (bpm >= minBpm_ && bpm <= maxBpm_) ? bpm : 0;
}

bool BpmDetector::update() {
  float old = bpm_;
  if (std::sqrt(energyAvg_) < silenceRms_) {  // silence: unlock right away
    bpm_ = 0;
    confidence_ = 0;
    candidateCount_ = 0;
    misses_ = 0;
    return bpm_ != old;
  }

  float conf;
  float est = estimate(&conf);
  confidence_ = conf;

  if (est == 0 || conf < kMinConfidence) {
    if (++misses_ >= kMissesToUnlock) {
      bpm_ = 0;
      candidateCount_ = 0;
    }
    return bpm_ != old;
  }
  misses_ = 0;

  if (bpm_ > 0 && close(est, bpm_)) {
    bpm_ += (est - bpm_) * 0.2f;  // same tempo: ease towards it
    candidateCount_ = 0;
  } else {
    // different tempo: switch once it repeats (2 times from unlocked, 3 when locked)
    if (candidateCount_ > 0 && close(est, candidate_)) {
      candidate_ = (candidate_ * candidateCount_ + est) / (candidateCount_ + 1);
      candidateCount_++;
    } else {
      candidate_ = est;
      candidateCount_ = 1;
    }
    if (candidateCount_ >= (bpm_ == 0 ? 2 : 3)) {
      bpm_ = candidate_;
      candidateCount_ = 0;
    }
  }
  if (bpm_ > 0) alignBeats();
  return bpm_ != old;
}
