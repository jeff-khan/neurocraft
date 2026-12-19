#include "sensors.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include "board_config.h"

namespace nc {
namespace sensors {

namespace {
constexpr size_t kHistoryLen = 256;  // ~5 s at 50 Hz
constexpr UBaseType_t kTaskPriority = 5;
constexpr uint32_t kTaskStack = 4096;
constexpr BaseType_t kTaskCore = 1;  // Wi-Fi runs on core 0
constexpr uint32_t kFlatWindowMs = 3000;

portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;
QueueHandle_t g_events = nullptr;
TaskHandle_t g_task = nullptr;

// ---- state owned by the sensor task (shared fields guarded by g_mux) ----
EyeChannel g_eye;
JawChannel g_jaw;
Ema g_eyeShort, g_jawShort;  // 0.5 s averages used for baseline capture
NcConfig g_pendingCfg;
volatile bool g_cfgPending = false;
bool g_eyeEnabled = true, g_jawEnabled = true;
volatile int8_t g_captureReq = -1, g_resetReq = -1;

SensorTelemetry g_tel;
HistorySample g_hist[kHistoryLen];
uint32_t g_histSeq = 0;  // sequence number of the newest sample

CalStats g_cal;
RunningStats g_calAct, g_calFilt;
uint32_t g_calStartMs = 0;

void configureChannels(const NcConfig& c) {
  g_eye.configure(c.eye, (float)timing::kSamplePeriodMs);
  g_jaw.configure(c.jaw, (float)timing::kSamplePeriodMs);
  g_eyeEnabled = c.eyeEnabled;
  g_jawEnabled = c.jawEnabled;
  const float a = emaAlphaFromTau(500.0f, (float)timing::kSamplePeriodMs);
  g_eyeShort.setAlpha(a);
  g_jawShort.setAlpha(a);
}

void post(EventType t, uint32_t now, uint32_t hold, bool suppressed) {
  SensorEvent ev{t, EventSource::Sensor, now, hold, suppressed};
  xQueueSend(g_events, &ev, 0);  // never block the sampler; drop if full
}

inline int16_t clamp16(float v) {
  if (v > 32767.f) return 32767;
  if (v < -32768.f) return -32768;
  return (int16_t)v;
}

void sensorTask(void*) {
  TickType_t lastWake = xTaskGetTickCount();
  const TickType_t period = pdMS_TO_TICKS(timing::kSamplePeriodMs);
  uint32_t lastUs = micros(), rateWindowStart = millis(), rateCount = 0;
  uint32_t eyeRailSince = 0, jawRailSince = 0;
  bool eyeRail = false, jawRail = false;
  uint32_t flatStart = millis();
  int flatMin = 4095, flatMax = 0;
  uint32_t decim = 0;

  for (;;) {
    vTaskDelayUntil(&lastWake, period);
    const uint32_t nowUs = micros();
    const uint32_t now = millis();
    bool overrun = (nowUs - lastUs) > 2 * timing::kSamplePeriodMs * 1000;
    lastUs = nowUs;

    if (g_cfgPending) {
      NcConfig c;
      portENTER_CRITICAL(&g_mux);
      c = g_pendingCfg;
      g_cfgPending = false;
      portEXIT_CRITICAL(&g_mux);
      configureChannels(c);
    }

    const int eyeRaw = analogRead(pins::kEyeAdc);
    const int jawRaw = analogRead(pins::kJawAdc);
    const bool loPlus = digitalRead(pins::kJawLeadOffPlus) == HIGH;
    const bool loMinus = digitalRead(pins::kJawLeadOffMinus) == HIGH;
    const bool leadOff = loPlus || loMinus;

    g_eyeShort.update((float)eyeRaw);
    g_jawShort.update((float)jawRaw);

    int8_t req = g_captureReq;
    if (req >= 0) {
      g_captureReq = -1;
      if (req == (int8_t)Channel::Eye) g_eye.captureBaseline(g_eyeShort.value());
      else g_jaw.captureBaseline(g_jawShort.value());
    }
    req = g_resetReq;
    if (req >= 0) {
      g_resetReq = -1;
      if (req == (int8_t)Channel::Eye) g_eye.resetFilters();
      else g_jaw.resetFilters();
    }

    DetResult er = g_eye.update((float)eyeRaw, now);
    DetResult jr = g_jaw.update((float)jawRaw, leadOff, now);

    // Rail / saturation monitoring (abnormal readings).
    auto atRail = [](int v) { return v <= hw::kAdcRailMargin || v >= hw::kAdcMaxCount - hw::kAdcRailMargin; };
    if (atRail(jawRaw)) { if (!jawRail) { jawRail = true; jawRailSince = now; } } else jawRail = false;
    // The eye input legitimately sits at 0 V with a digital-output module, so
    // only the upper rail counts as saturation for the eye channel.
    if (eyeRaw >= hw::kAdcMaxCount - hw::kAdcRailMargin) { if (!eyeRail) { eyeRail = true; eyeRailSince = now; } } else eyeRail = false;
    const bool jawSat = jawRail && (now - jawRailSince) >= timing::kSaturationMs;
    const bool eyeSat = eyeRail && (now - eyeRailSince) >= timing::kSaturationMs;

    // Flat-signal hint for the eye channel.
    if (eyeRaw < flatMin) flatMin = eyeRaw;
    if (eyeRaw > flatMax) flatMax = eyeRaw;
    bool flatDone = (now - flatStart) >= kFlatWindowMs;
    bool flat = false;
    if (flatDone) {
      flat = (flatMax - flatMin) < 4 && flatMax < 40;
      flatStart = now; flatMin = 4095; flatMax = 0;
    }

    portENTER_CRITICAL(&g_mux);
    const bool calActive = g_cal.active;
    portEXIT_CRITICAL(&g_mux);

    if (g_eyeEnabled && er != DetResult::None) {
      uint32_t hold = g_eye.detector().lastHoldMs();
      if (er == DetResult::Event) post(EventType::Next, now, hold, calActive);
      else post(er == DetResult::RejectedShort ? EventType::EyeRejectedShort : EventType::EyeRejectedLong, now, hold, calActive);
    }
    if (g_jawEnabled && jr != DetResult::None) {
      uint32_t hold = g_jaw.detector().lastHoldMs();
      if (jr == DetResult::Event) post(EventType::Select, now, hold, calActive);
      else post(jr == DetResult::RejectedShort ? EventType::JawRejectedShort : EventType::JawRejectedLong, now, hold, calActive);
    }

    const ChannelSnapshot& es = g_eye.snapshot();
    const ChannelSnapshot& js = g_jaw.snapshot();

    portENTER_CRITICAL(&g_mux);
    g_tel.eye.snap = es;
    g_tel.eye.threshold = g_eye.detector().params().threshold;
    g_tel.eye.release = g_eye.detector().params().releaseThreshold;
    g_tel.eye.holdMs = g_eye.detector().currentHoldMs(now);
    g_tel.jaw.snap = js;
    g_tel.jaw.threshold = g_jaw.detector().params().threshold;
    g_tel.jaw.release = g_jaw.detector().params().releaseThreshold;
    g_tel.jaw.holdMs = g_jaw.detector().currentHoldMs(now);
    g_tel.jawLeadOffPlus = loPlus;
    g_tel.jawLeadOffMinus = loMinus;
    g_tel.jawSaturated = jawSat;
    g_tel.eyeSaturated = eyeSat;
    if (flatDone) g_tel.eyeFlat = flat;
    g_tel.jawNoise = g_jaw.noiseFloor();
    g_tel.samples++;
    if (overrun) g_tel.overruns++;
    if (g_eyeEnabled && er == DetResult::Event) g_tel.eyeEvents++;
    if (g_eyeEnabled && (er == DetResult::RejectedShort || er == DetResult::RejectedLong)) g_tel.eyeRejected++;
    if (g_jawEnabled && jr == DetResult::Event) g_tel.jawEvents++;
    if (g_jawEnabled && (jr == DetResult::RejectedShort || jr == DetResult::RejectedLong)) g_tel.jawRejected++;
    if (++decim >= timing::kHistoryDecimation) {
      decim = 0;
      g_histSeq++;
      HistorySample& h = g_hist[g_histSeq % kHistoryLen];
      h.eyeFilt = clamp16(es.filtered);
      h.eyeBase = clamp16(es.baseline);
      h.eyeAct = clamp16(es.activation);
      h.jawRaw = clamp16(js.raw);
      h.jawEnv = clamp16(js.activation);
    }
    if (g_cal.active) {
      const ChannelSnapshot& s = (g_cal.ch == Channel::Eye) ? es : js;
      g_calAct.add(s.activation);
      g_calFilt.add(s.filtered);
      DetResult r = (g_cal.ch == Channel::Eye) ? er : jr;
      if (r == DetResult::Event) g_cal.eventsSeen++;
    }
    portEXIT_CRITICAL(&g_mux);

    rateCount++;
    if (now - rateWindowStart >= 1000) {
      float hz = rateCount * 1000.0f / (float)(now - rateWindowStart);
      portENTER_CRITICAL(&g_mux);
      g_tel.rateHz = hz;
      portEXIT_CRITICAL(&g_mux);
      rateCount = 0;
      rateWindowStart = now;
    }
  }
}
}  // namespace

bool begin(const NcConfig& cfg) {
  analogReadResolution(12);
  // 11 dB attenuation gives the widest input range (roughly 0.15-3.1 V usable
  // on ESP32 per Espressif ADC docs); the exact range is chip-calibrated.
  analogSetPinAttenuation(pins::kJawAdc, ADC_11db);
  analogSetPinAttenuation(pins::kEyeAdc, ADC_11db);
  // GPIO32/33 have internal pulls, but the AD8232 LO outputs are driven logic
  // outputs, so no pull is enabled (a pull-down would hide a disconnected wire
  // as "lead connected"; see docs/03-wiring.md).
  pinMode(pins::kJawLeadOffPlus, INPUT);
  pinMode(pins::kJawLeadOffMinus, INPUT);
  pinMode(pins::kEyeAdc, INPUT);
  pinMode(pins::kJawAdc, INPUT);

  configureChannels(cfg);
  g_events = xQueueCreate(16, sizeof(SensorEvent));
  if (!g_events) return false;
  return xTaskCreatePinnedToCore(sensorTask, "nc_sensors", kTaskStack, nullptr, kTaskPriority, &g_task, kTaskCore) == pdPASS;
}

void applyConfig(const NcConfig& cfg) {
  portENTER_CRITICAL(&g_mux);
  g_pendingCfg = cfg;
  g_cfgPending = true;
  portEXIT_CRITICAL(&g_mux);
}

bool pollEvent(SensorEvent& ev) { return g_events && xQueueReceive(g_events, &ev, 0) == pdTRUE; }

bool inject(EventType t, EventSource src) {
  if (!g_events || (t != EventType::Next && t != EventType::Select)) return false;
  SensorEvent ev{t, src, millis(), 0, false};
  return xQueueSend(g_events, &ev, 0) == pdTRUE;
}

void telemetry(SensorTelemetry& out) {
  portENTER_CRITICAL(&g_mux);
  out = g_tel;
  portEXIT_CRITICAL(&g_mux);
}

size_t history(uint32_t sinceSeq, HistorySample* out, size_t max, uint32_t& latestSeq) {
  portENTER_CRITICAL(&g_mux);
  latestSeq = g_histSeq;
  uint32_t oldest = (g_histSeq >= kHistoryLen) ? g_histSeq - kHistoryLen + 1 : 1;
  uint32_t start = sinceSeq + 1;
  if (start < oldest) start = oldest;
  if (g_histSeq >= start && g_histSeq - start + 1 > max) start = g_histSeq - (uint32_t)max + 1;
  size_t n = 0;
  for (uint32_t s = start; s <= g_histSeq && n < max; s++) out[n++] = g_hist[s % kHistoryLen];
  portEXIT_CRITICAL(&g_mux);
  return n;
}

void calStart(Channel ch) {
  portENTER_CRITICAL(&g_mux);
  g_calAct.reset();
  g_calFilt.reset();
  g_cal = CalStats();
  g_cal.active = true;
  g_cal.ch = ch;
  g_calStartMs = millis();
  portEXIT_CRITICAL(&g_mux);
}

void calStop() {
  portENTER_CRITICAL(&g_mux);
  if (g_cal.active) g_cal.durationMs = millis() - g_calStartMs;
  g_cal.active = false;
  portEXIT_CRITICAL(&g_mux);
}

void calStats(CalStats& out) {
  portENTER_CRITICAL(&g_mux);
  out = g_cal;
  out.n = g_calAct.count();
  out.actMin = g_calAct.min();
  out.actMax = g_calAct.max();
  out.actMean = g_calAct.mean();
  out.actStd = g_calAct.stddev();
  out.filtMean = g_calFilt.mean();
  out.filtStd = g_calFilt.stddev();
  if (g_cal.active) out.durationMs = millis() - g_calStartMs;
  portEXIT_CRITICAL(&g_mux);
}

void captureBaseline(Channel ch) { g_captureReq = (int8_t)ch; }
void resetBaseline(Channel ch) { g_resetReq = (int8_t)ch; }

}  // namespace sensors
}  // namespace nc
