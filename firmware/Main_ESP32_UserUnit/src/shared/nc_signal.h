// NeuroCraft shared signal-processing primitives.
// Pure C++ (no Arduino dependencies) so the same code runs on the ESP32 and in
// the host unit tests under tests/host/.
//
// CANONICAL COPY: firmware/shared/. tools/sync_shared.py copies this file into
// each sketch's src/shared/ folder. Edit here, then run the sync script.
#pragma once
// Include guard as well: the host tests see both the canonical file and a
// sketch copy; identical guards make them collapse into one definition.
#ifndef NC_SHARED_NC_SIGNAL_H
#define NC_SHARED_NC_SIGNAL_H
#include <stdint.h>

namespace nc {

// Exponential moving average. alpha in (0, 1]; alpha = 1 means "no smoothing".
class Ema {
 public:
  void setAlpha(float alpha);
  float alpha() const { return alpha_; }
  float update(float x);
  void reset(float value);
  void clear() { initialized_ = false; }
  bool initialized() const { return initialized_; }
  float value() const { return value_; }

 private:
  float alpha_ = 1.0f;
  float value_ = 0.0f;
  bool initialized_ = false;
};

// Converts a time constant to an EMA coefficient for a fixed sample period.
// tauMs <= 0 returns 1 (filter disabled).
float emaAlphaFromTau(float tauMs, float samplePeriodMs);

// Detector state machine states. Names match the dashboard and docs.
enum class DetState : uint8_t {
  Idle = 0,       // armed, waiting for activation >= threshold
  Candidate = 1,  // above threshold, minimum duration not yet reached
  Active = 2,     // minimum duration reached; event will fire on release
  Release = 3,    // activation fell below release threshold; confirming
  Cooldown = 4,   // event (or rejection) handled; waiting before re-arming
};

const char* detStateName(DetState s);

// Detector parameters. Activation units are whatever the channel feeds in
// (ADC counts above baseline for both NeuroCraft channels).
struct DetectorParams {
  float threshold = 0;         // enter CANDIDATE when activation >= threshold
  float releaseThreshold = 0;  // must be < threshold (hysteresis band)
  uint32_t minActiveMs = 0;    // hold needed before an event can qualify
  uint32_t maxActiveMs = 0;    // 0 = no limit; longer holds are rejected
  uint32_t releaseMs = 0;      // activation must stay below release this long
  uint32_t cooldownMs = 0;     // dead time after an event before re-arming
};

enum class DetResult : uint8_t {
  None = 0,
  Event = 1,          // exactly one per qualifying hold, emitted on release
  RejectedShort = 2,  // released before minActiveMs (e.g. a natural blink)
  RejectedLong = 3,   // held longer than maxActiveMs (no event on release)
};

// Hysteresis + duration + cooldown state machine.
// Guarantees: one Event per hold; no re-trigger while the input stays active;
// cooldown ends only once the activation has dropped below releaseThreshold.
class EventDetector {
 public:
  void configure(const DetectorParams& p) { params_ = p; }
  const DetectorParams& params() const { return params_; }
  DetResult update(float activation, uint32_t nowMs);
  void reset();
  DetState state() const { return state_; }
  // Duration of the most recent completed hold (threshold crossing to the
  // start of the confirmed release), in ms.
  uint32_t lastHoldMs() const { return lastHoldMs_; }
  // Current hold duration while in CANDIDATE/ACTIVE/RELEASE, else 0.
  uint32_t currentHoldMs(uint32_t nowMs) const;

 private:
  DetectorParams params_;
  DetState state_ = DetState::Idle;
  uint32_t holdStartMs_ = 0;
  uint32_t belowSinceMs_ = 0;
  bool below_ = false;
  bool rejectedLong_ = false;
  uint32_t cooldownStartMs_ = 0;
  uint32_t lastHoldMs_ = 0;
};

// Running statistics used by the calibration recorder (Welford's algorithm).
class RunningStats {
 public:
  void reset();
  void add(float x);
  uint32_t count() const { return n_; }
  float mean() const { return n_ ? mean_ : 0.0f; }
  float stddev() const;
  float min() const { return n_ ? min_ : 0.0f; }
  float max() const { return n_ ? max_ : 0.0f; }

 private:
  uint32_t n_ = 0;
  double mean_ = 0, m2_ = 0;
  float min_ = 0, max_ = 0;
};

// Eye channel: smoothing -> baseline -> polarity-corrected deviation.
struct EyeChannelParams {
  float smoothingTauMs = 10;    // raw smoothing
  float baselineTauMs = 5000;   // slow baseline tracker
  bool adaptBaseline = true;    // false = baseline only changes on capture
  int8_t polarity = 1;          // +1: closed eye raises the signal, -1: lowers
  DetectorParams detector;
};

// Jaw channel (AD8232 output): baseline removal -> rectification -> envelope.
struct JawChannelParams {
  float baselineTauMs = 1000;   // tracks the AD8232 reference (mid-supply)
  float envelopeTauMs = 60;     // envelope smoothing of |raw - baseline|
  bool adaptBaseline = true;
  DetectorParams detector;
};

struct ChannelSnapshot {
  float raw = 0;
  float filtered = 0;   // eye: smoothed raw; jaw: raw (AD8232 already filters)
  float baseline = 0;
  float deviation = 0;  // filtered - baseline (signed)
  float activation = 0; // value fed to the detector
  DetState state = DetState::Idle;
};

class EyeChannel {
 public:
  void configure(const EyeChannelParams& p, float samplePeriodMs);
  DetResult update(float raw, uint32_t nowMs);
  void captureBaseline(float value) { baseline_.reset(value); }
  void resetFilters();
  const ChannelSnapshot& snapshot() const { return snap_; }
  EventDetector& detector() { return det_; }

 private:
  EyeChannelParams p_;
  Ema smooth_, baseline_;
  EventDetector det_;
  ChannelSnapshot snap_;
};

class JawChannel {
 public:
  void configure(const JawChannelParams& p, float samplePeriodMs);
  // leadOff: true when the AD8232 reports an electrode disconnected. While
  // true the detector is held in reset and no events are produced.
  DetResult update(float raw, bool leadOff, uint32_t nowMs);
  void captureBaseline(float value) { baseline_.reset(value); }
  void resetFilters();
  const ChannelSnapshot& snapshot() const { return snap_; }
  float noiseFloor() const { return noise_.value(); }
  EventDetector& detector() { return det_; }

 private:
  JawChannelParams p_;
  Ema baseline_, envelope_, noise_;
  EventDetector det_;
  ChannelSnapshot snap_;
};

}  // namespace nc

#endif  // NC_SHARED_NC_SIGNAL_H
