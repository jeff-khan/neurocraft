// Biological signal acquisition and event detection (Main ESP32).
//
// A dedicated FreeRTOS task samples both ADC channels at a fixed 500 Hz with
// vTaskDelayUntil, runs the filters and the detector state machines, and posts
// NEXT / SELECT events to a queue. Task separation is justified here: the OLED
// frame transfer (~25 ms) and HTTP handling in loop() would otherwise cause
// irregular sampling and distort the duration measurements the detectors rely on.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "nc_config.h"
#include "shared/nc_signal.h"

namespace nc {

enum class Channel : uint8_t { Eye = 0, Jaw = 1 };

enum class EventType : uint8_t {
  Next,             // qualifying eye event (or manual test)
  Select,           // qualifying jaw event (or manual test)
  EyeRejectedShort, // e.g. natural blink: shown on dashboard, no navigation
  EyeRejectedLong,
  JawRejectedShort,
  JawRejectedLong,
};

enum class EventSource : uint8_t { Sensor, Dashboard, SerialConsole };

struct SensorEvent {
  EventType type;
  EventSource source;
  uint32_t ms;
  uint32_t holdMs;
  bool suppressed;  // detected during calibration: reported, not acted on
};

struct ChannelTelemetry {
  ChannelSnapshot snap;
  float threshold = 0, release = 0;
  uint32_t holdMs = 0;
};

struct SensorTelemetry {
  ChannelTelemetry eye, jaw;
  bool jawLeadOffPlus = false, jawLeadOffMinus = false;
  bool jawSaturated = false, eyeSaturated = false;
  bool eyeFlat = false;  // no variation near 0 V for 3 s (hint only; see docs)
  float jawNoise = 0;
  uint32_t samples = 0, overruns = 0;
  float rateHz = 0;
  uint32_t eyeEvents = 0, jawEvents = 0, eyeRejected = 0, jawRejected = 0;
};

struct HistorySample {
  int16_t eyeFilt, eyeBase, eyeAct, jawRaw, jawEnv;
};

struct CalStats {
  bool active = false;
  Channel ch = Channel::Eye;
  uint32_t n = 0, durationMs = 0;
  float actMin = 0, actMax = 0, actMean = 0, actStd = 0;
  float filtMean = 0, filtStd = 0;
  uint32_t eventsSeen = 0;  // detector events while recording (suppressed)
};

namespace sensors {
bool begin(const NcConfig& cfg);
void applyConfig(const NcConfig& cfg);   // thread-safe; picked up within one sample
bool pollEvent(SensorEvent& ev);         // non-blocking
bool inject(EventType t, EventSource src);  // manual NEXT/SELECT tests
void telemetry(SensorTelemetry& out);
// Copies history samples newer than sinceSeq (oldest first). Returns count;
// latestSeq receives the newest sequence number.
size_t history(uint32_t sinceSeq, HistorySample* out, size_t max, uint32_t& latestSeq);
void calStart(Channel ch);
void calStop();
void calStats(CalStats& out);
void captureBaseline(Channel ch);  // baseline := short (0.5 s) average of the signal
void resetBaseline(Channel ch);    // re-initialise the channel's filters
}  // namespace sensors

}  // namespace nc
