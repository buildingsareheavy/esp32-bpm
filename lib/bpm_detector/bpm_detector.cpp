#include "bpm_detector.h"

#include <cmath>
#include <cstdlib>

namespace {
const float kPi = 3.14159265f;
const float kMinConfidence = 0.30f;  // below this, an estimate is ignored (ESP32 idle noise reached 0.25, music ~0.6)
const float kBandWeight = 0.7f;      // mid and high onsets, relative to bass
const float kBandFloor = 100;        // energy (RMS 10) added before the log, so noise makes no onsets
const int kLocalFrames = 20;         // +-100 ms: an onset must stand out from this neighbourhood
const float kSlowTie = 0.96f;    // how close the half tempo must score to win a half/double tie
const float kMaxOnset = 0.7f;       // one hit counts at most this much, so a sudden jump (music
                                    // starting) doesn't drown out the beats for the next 8 s
const int kGuessFrames = 300;        // 1.5 s of history before an early guess
const int kMinFrames = 400;          // 2 s before an estimate counts towards a lock
const int kForgetFrames = 400;       // 2 s of silence = a new song; shorter gaps are part of the music
const float kSearchDownTo = 70;      // tempos found below minBpm are doubled
const int kSmoothFrames = 2;         // +-10 ms: lets beats that are a little early or late still line up
const float kAgree = 0.03f;         // estimates within 3% count as the same tempo
const int kMissesToUnlock = 32;     // ~8 s without a clear beat (e.g. a breakdown) -> "---"

const int kEstablished = 32;         // a lock confirmed this many times (~8 s) is protected:
const int kRatioSwitch = 32;         // it takes ~8 s of agreement to jump to a related tempo

bool close(float a, float b) { return std::fabs(a - b) <= kAgree * b; }

// Tempos at these ratios to the locked one are usually a rhythm inside the same track (dotted
// notes, triplets, half time), not a new track.
bool related(float est, float bpm) {
  static const float ratios[] = {0.5f, 2.0f / 3, 0.75f, 0.8f, 1.25f, 4.0f / 3, 1.5f, 2.0f};
  for (float r : ratios)
    if (close(est, r * bpm)) return true;
  return false;
}
}  // namespace

BpmDetector::BpmDetector(float sampleRate, float minBpm, float maxBpm)
{
  hop_ = (int)(sampleRate * 0.005f + 0.5f);
  frameRate_ = sampleRate / hop_;
  setRange(minBpm, maxBpm);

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

  midHpK_ = 1 - std::exp(-2 * kPi * 200 / sampleRate);
  midLpK_ = 1 - std::exp(-2 * kPi * 1200 / sampleRate);
  highA_ = std::exp(-2 * kPi * 2250 / sampleRate);
}

void BpmDetector::setRange(float minBpm, float maxBpm) {
  minBpm_ = minBpm;
  maxBpm_ = maxBpm;
  lagMin_ = (int)std::floor(frameRate_ * 60 / maxBpm);
  lagMax_ = (int)std::ceil(frameRate_ * 60 / minBpm);
  lagSlow_ = (int)std::ceil(frameRate_ * 60 / std::fmin(minBpm, kSearchDownTo));
  bpm_ = guess_ = memory_ = candidate_ = 0;
  candidateCount_ = agreed_ = misses_ = 0;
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

  // mid: remove everything below 200 Hz, then low-pass at 1200 Hz
  midLow_ += (y - midLow_) * midHpK_;
  mid_ += (y - midLow_ - mid_) * midLpK_;
  midEnv_ += (mid_ * mid_ - midEnv_) * envK_ * 2;

  // high: one-pole high-pass
  high_ = highA_ * (high_ + y - highX_);
  highX_ = y;
  highEnv_ += (high_ * high_ - highEnv_) * envK_ * 2;

  fullSum_ += y * y;

  if (++hopCount_ == hop_) {
    hopCount_ = 0;
    fullAvg_ += (fullSum_ / hop_ - fullAvg_) * 0.02f;  // ~0.25 s average
    fullSum_ = 0;
    addFrame(env2_);
  }
}

void BpmDetector::addFrame(float e) {
  energyAvg_ += (e - energyAvg_) * 0.02f;  // ~0.25 s average, for bassRms()

  float l = std::log(e + 1.0f);
  float o = l > prevLog_ ? l - prevLog_ : 0;
  prevLog_ = l;

  bassOnset_[pos_] = std::fmin(o, kMaxOnset);

  float m = std::log(midEnv_ + kBandFloor), h = std::log(highEnv_ + kBandFloor);
  if (m > prevMidLog_) o += kBandWeight * (m - prevMidLog_);
  if (h > prevHighLog_) o += kBandWeight * (h - prevHighLog_);
  prevMidLog_ = m;
  prevHighLog_ = h;
  onset_[pos_] = std::fmin(o, kMaxOnset);
  pos_ = (pos_ + 1) % kFrames;
  if (count_ < kFrames) count_++;
  // after a long silence, forget the history, so the next song starts fresh
  silentFrames_ = fullAvg_ < silenceRms_ * silenceRms_ ? silentFrames_ + 1 : 0;
  if (silentFrames_ >= kForgetFrames) count_ = 0;

  // predicted beats, only while locked
  frameCount_++;
  if (hasAligned_.load()) {
    nextBeat_ = alignedBeat_;
    hasAligned_.store(false);
  }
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
      if (back >= snapCount_) break;
      score += bassWork_[snapCount_ - 1 - back];
    }
    if (score > bestScore) {
      bestScore = score;
      bestOffset = off;
    }
  }
  double next = (snapFrame_ - 1 - bestOffset) + period;
  while (next <= snapFrame_) next += period;
  alignedBeat_ = next;
  hasAligned_.store(true);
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
  const int n = snapCount_;
  if (n < kGuessFrames) return 0;

  // keep only what rises above the local average
  float sum = 0;
  int lo = 0, hi = 0;  // window is raw_[lo..hi-1]
  for (int i = 0; i < n; i++) raw_[i] = work_[i];
  for (int i = 0; i < n; i++) {
    while (hi < n && hi <= i + kLocalFrames) sum += raw_[hi++];
    while (lo < i - kLocalFrames) sum -= raw_[lo++];
    work_[i] = std::fmax(0.0f, raw_[i] - sum / (hi - lo));
  }

  // smooth (triangle), then remove the mean
  for (int i = 0; i < n; i++) raw_[i] = work_[i];
  float mean = 0;
  for (int i = 0; i < n; i++) {
    float s = 0, w = 0;
    for (int j = -kSmoothFrames; j <= kSmoothFrames; j++) {
      if (i + j < 0 || i + j >= n) continue;
      float k = kSmoothFrames + 1 - std::abs(j);
      s += k * raw_[i + j];
      w += k;
    }
    work_[i] = s / w;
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
  for (int lag = lagMin_; lag <= lagSlow_; lag++) {
    float next = ac(lag + 1);
    if (cur > prev && cur >= next && cur > bestVal) {
      best = lag;
      bestVal = cur;
    }
    prev = cur;
    cur = next;
  }
  if (best == 0) return 0;
  // half/double tie: if the slower tempo (twice the delay) matches about as well, take it
  if (2 * best <= lagSlow_) {
    float slow;
    int lag2 = (int)(peakNear(2 * best, &slow) + 0.5f);
    if (slow >= kSlowTie * bestVal) {
      best = lag2;
      bestVal = std::fmax(slow, bestVal);
    }
  }
  // long delays overlap less of the history; correct for that, or short histories score too low
  *confidence = bestVal / zero * n / (n - best);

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
  if (bpm < minBpm_ && 2 * bpm <= maxBpm_) bpm *= 2;
  return (bpm >= minBpm_ && bpm <= maxBpm_) ? bpm : 0;
}

void BpmDetector::snapshot() {
  snapCount_ = count_;
  snapFrame_ = frameCount_;
  snapEnergy_ = fullAvg_;
  int start = (pos_ - count_ + kFrames) % kFrames;  // oldest first
  for (int i = 0; i < count_; i++) {
    work_[i] = onset_[(start + i) % kFrames];
    bassWork_[i] = bassOnset_[(start + i) % kFrames];
  }
}

bool BpmDetector::process() {
  float old = bpm_;
  if (std::sqrt(snapEnergy_) < silenceRms_) {  // silence: unlock right away
    bpm_ = 0;
    confidence_ = 0;
    candidateCount_ = 0;
    agreed_ = 0;
    memory_ = 0;
    misses_ = 0;
    guess_ = 0;
    return bpm_ != old;
  }

  float conf;
  float est = estimate(&conf);
  confidence_ = conf;

  if (est == 0 || conf < kMinConfidence) {
    if (++misses_ >= kMissesToUnlock) {
      if (bpm_ > 0 && agreed_ >= kEstablished) memory_ = bpm_;
      if (bpm_ > 0) guess_ = bpm_;  // still shown, as unconfirmed
      bpm_ = 0;
      candidateCount_ = 0;
    }
    return bpm_ != old;
  }
  misses_ = 0;

  if (bpm_ == 0) {
    guess_ = est;
    if (snapCount_ < kMinFrames) return false;  // too little to lock on yet
  }

  if (bpm_ > 0 && close(est, bpm_)) {
    bpm_ += (est - bpm_) * 0.1f;  // same tempo: ease towards it
    candidateCount_ = 0;
    agreed_++;
  } else {
    // different tempo: switch once it repeats (2 times from unlocked, 6 when locked,
    // kRatioSwitch if it is a related tempo)
    if (candidateCount_ > 0 && close(est, candidate_)) {
      candidate_ = (candidate_ * candidateCount_ + est) / (candidateCount_ + 1);
      candidateCount_++;
    } else {
      candidate_ = est;
      candidateCount_ = 1;
    }
    float known = bpm_ > 0 ? bpm_ : memory_;
    bool isProtected = known > 0 && agreed_ >= kEstablished && related(candidate_, known);
    int needed = isProtected ? kRatioSwitch : bpm_ == 0 ? 2 : 6;
    if (candidateCount_ >= needed) {
      bpm_ = candidate_;
      candidateCount_ = 0;
      agreed_ = close(bpm_, memory_) ? kEstablished : 0;  // found the same tempo again
      memory_ = 0;
    }
  }
  if (bpm_ > 0) alignBeats();
  return bpm_ != old;
}
