// See nc_signal.h. CANONICAL COPY lives in firmware/shared/.
#include "nc_signal.h"

#include <math.h>

namespace nc {

void Ema::setAlpha(float alpha) {
  if (alpha <= 0.0f) alpha = 1e-6f;
  if (alpha > 1.0f) alpha = 1.0f;
  alpha_ = alpha;
}

float Ema::update(float x) {
  if (!initialized_) {
    value_ = x;
    initialized_ = true;
  } else {
    value_ += alpha_ * (x - value_);
  }
  return value_;
}

void Ema::reset(float value) {
  value_ = value;
  initialized_ = true;
}

float emaAlphaFromTau(float tauMs, float samplePeriodMs) {
  if (tauMs <= 0.0f || samplePeriodMs <= 0.0f) return 1.0f;
  return samplePeriodMs / (tauMs + samplePeriodMs);
}

const char* detStateName(DetState s) {
  switch (s) {
    case DetState::Idle: return "IDLE";
    case DetState::Candidate: return "CANDIDATE";
    case DetState::Active: return "ACTIVE";
    case DetState::Release: return "RELEASE";
    case DetState::Cooldown: return "COOLDOWN";
  }
  return "?";
}

// Wrap-safe "elapsed since" for millis()-style counters.
static inline uint32_t elapsed(uint32_t now, uint32_t since) { return now - since; }

void EventDetector::reset() {
  state_ = DetState::Idle;
  below_ = false;
  rejectedLong_ = false;
}

uint32_t EventDetector::currentHoldMs(uint32_t nowMs) const {
  switch (state_) {
    case DetState::Candidate:
    case DetState::Active:
    case DetState::Release:
      return elapsed(nowMs, holdStartMs_);
    default:
      return 0;
  }
}

DetResult EventDetector::update(float a, uint32_t now) {
  const DetectorParams& p = params_;
  switch (state_) {
    case DetState::Idle:
      if (a >= p.threshold) {
        state_ = DetState::Candidate;
        holdStartMs_ = now;
        below_ = false;
        rejectedLong_ = false;
      }
      return DetResult::None;

    case DetState::Candidate: {
      if (a < p.releaseThreshold) {
        if (!below_) { below_ = true; belowSinceMs_ = now; }
        if (elapsed(now, belowSinceMs_) >= p.releaseMs) {
          lastHoldMs_ = elapsed(belowSinceMs_, holdStartMs_);
          state_ = DetState::Idle;  // short activation: a natural blink etc.
          below_ = false;
          return DetResult::RejectedShort;
        }
      } else {
        below_ = false;
      }
      if (elapsed(now, holdStartMs_) >= p.minActiveMs && !below_) {
        state_ = DetState::Active;
      }
      return DetResult::None;
    }

    case DetState::Active:
      if (p.maxActiveMs > 0 && !rejectedLong_ &&
          elapsed(now, holdStartMs_) > p.maxActiveMs) {
        rejectedLong_ = true;
        if (a < p.releaseThreshold) { state_ = DetState::Release; below_ = true; belowSinceMs_ = now; }
        return DetResult::RejectedLong;
      }
      if (a < p.releaseThreshold) {
        state_ = DetState::Release;
        below_ = true;
        belowSinceMs_ = now;
        // releaseMs == 0 confirms immediately on this same sample.
        if (p.releaseMs == 0) return update(a, now);
      }
      return DetResult::None;

    case DetState::Release:
      if (a >= p.releaseThreshold) {
        state_ = DetState::Active;  // dip was too short to count as release
        below_ = false;
        return DetResult::None;
      }
      if (elapsed(now, belowSinceMs_) >= p.releaseMs) {
        lastHoldMs_ = elapsed(belowSinceMs_, holdStartMs_);
        state_ = DetState::Cooldown;
        cooldownStartMs_ = now;
        below_ = false;
        if (rejectedLong_) {
          rejectedLong_ = false;
          return DetResult::None;  // RejectedLong was already reported
        }
        return DetResult::Event;
      }
      return DetResult::None;

    case DetState::Cooldown:
      if (elapsed(now, cooldownStartMs_) >= p.cooldownMs && a < p.releaseThreshold) {
        state_ = DetState::Idle;
      }
      return DetResult::None;
  }
  return DetResult::None;
}

void RunningStats::reset() {
  n_ = 0;
  mean_ = m2_ = 0;
  min_ = max_ = 0;
}

void RunningStats::add(float x) {
  if (n_ == 0) { min_ = max_ = x; }
  if (x < min_) min_ = x;
  if (x > max_) max_ = x;
  n_++;
  double d = x - mean_;
  mean_ += d / n_;
  m2_ += d * (x - mean_);
}

float RunningStats::stddev() const {
  if (n_ < 2) return 0.0f;
  return (float)sqrt(m2_ / (n_ - 1));
}

// ---------------- Eye channel ----------------
void EyeChannel::configure(const EyeChannelParams& p, float samplePeriodMs) {
  p_ = p;
  smooth_.setAlpha(emaAlphaFromTau(p.smoothingTauMs, samplePeriodMs));
  baseline_.setAlpha(emaAlphaFromTau(p.baselineTauMs, samplePeriodMs));
  det_.configure(p.detector);
}

void EyeChannel::resetFilters() {
  smooth_.clear();
  baseline_.clear();
  det_.reset();
}

DetResult EyeChannel::update(float raw, uint32_t nowMs) {
  float f = smooth_.update(raw);
  if (!baseline_.initialized()) baseline_.reset(f);
  float dev = f - baseline_.value();
  float act = dev * (p_.polarity >= 0 ? 1.0f : -1.0f);
  // Only adapt the baseline while armed and clearly below threshold, so a
  // deliberate long eye closure does not get absorbed into the baseline.
  if (p_.adaptBaseline && det_.state() == DetState::Idle &&
      act < p_.detector.releaseThreshold) {
    baseline_.update(f);
  }
  DetResult r = det_.update(act, nowMs);
  snap_.raw = raw;
  snap_.filtered = f;
  snap_.baseline = baseline_.value();
  snap_.deviation = dev;
  snap_.activation = act;
  snap_.state = det_.state();
  return r;
}

// ---------------- Jaw channel ----------------
void JawChannel::configure(const JawChannelParams& p, float samplePeriodMs) {
  p_ = p;
  baseline_.setAlpha(emaAlphaFromTau(p.baselineTauMs, samplePeriodMs));
  envelope_.setAlpha(emaAlphaFromTau(p.envelopeTauMs, samplePeriodMs));
  noise_.setAlpha(emaAlphaFromTau(2000.0f, samplePeriodMs));
  det_.configure(p.detector);
}

void JawChannel::resetFilters() {
  baseline_.clear();
  envelope_.clear();
  noise_.clear();
  det_.reset();
}

DetResult JawChannel::update(float raw, bool leadOff, uint32_t nowMs) {
  if (!baseline_.initialized()) baseline_.reset(raw);
  float dev = raw - baseline_.value();
  float env = envelope_.update(fabsf(dev));
  DetResult r = DetResult::None;
  if (leadOff) {
    det_.reset();
    envelope_.reset(0);
    env = 0;
  } else {
    if (p_.adaptBaseline && det_.state() == DetState::Idle) baseline_.update(raw);
    if (det_.state() == DetState::Idle) noise_.update(env);
    r = det_.update(env, nowMs);
  }
  snap_.raw = raw;
  snap_.filtered = raw;
  snap_.baseline = baseline_.value();
  snap_.deviation = dev;
  snap_.activation = env;
  snap_.state = det_.state();
  return r;
}

}  // namespace nc
