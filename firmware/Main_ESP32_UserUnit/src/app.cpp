#include "app.h"

#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_random.h>

#include "board_config.h"
#include "config_store.h"
#include "display.h"
#include "phrase_navigator.h"
#include "speaker_link.h"
#include "web_api.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Missing src/secrets.h: copy src/secrets.example.h to src/secrets.h and set NC_DEFAULT_AP_PASSWORD."
#endif

namespace nc {
namespace app {

namespace {
NcConfig g_cfg;
bool g_dirty = false;
char g_report[160] = "";
PhraseNavigator g_nav;
char g_status[24] = "STARTING";
uint32_t g_statusUntil = 0;
uint32_t g_bootId = 0;
uint32_t g_rebootAt = 0;
uint32_t g_lastDisplay = 0, g_lastPlot = 0, g_lastDiag = 0;
enum class PlotMode { Off, Eye, Jaw } g_plot = PlotMode::Off;
char g_serialLine[64];
size_t g_serialLen = 0;

constexpr size_t kEventLog = 12;
LoggedEvent g_log[kEventLog];
size_t g_logHead = 0, g_logCount = 0;

void logEvent(const char* fmt, ...) {
  LoggedEvent& e = g_log[(g_logHead + g_logCount) % kEventLog];
  if (g_logCount == kEventLog) g_logHead = (g_logHead + 1) % kEventLog;
  else g_logCount++;
  e.ms = millis();
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(e.text, sizeof e.text, fmt, ap);
  va_end(ap);
  Serial.printf("[event %lu] %s\n", (unsigned long)e.ms, e.text);
}

const char* sourceName(EventSource s) {
  return s == EventSource::Sensor ? "sensor" : (s == EventSource::Dashboard ? "dashboard" : "serial");
}

void startAccessPoint() {
  char pw[65];
  if (!store::loadApPassword(pw, sizeof pw)) {
    strncpy(pw, NC_DEFAULT_AP_PASSWORD, sizeof pw - 1);
    pw[sizeof pw - 1] = '\0';
  }
  if (!apPasswordValid(pw)) {
    Serial.println("[wifi] ERROR: AP password must be 8..63 printable characters; AP not started");
    return;
  }
  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);  // lower, steadier latency for the speaker link
  IPAddress ip(net::kApIp[0], net::kApIp[1], net::kApIp[2], net::kApIp[3]);
  WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0));
  bool ok = WiFi.softAP(net::kApSsid, pw, net::kApChannel, 0, net::kApMaxClients);
  Serial.printf("[wifi] SoftAP '%s' %s, IP %s\n", net::kApSsid, ok ? "started" : "FAILED",
                WiFi.softAPIP().toString().c_str());
}

void i2cScan() {
  Serial.print("[i2c] devices found:");
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { Serial.printf(" 0x%02X", a); found++; }
  }
  Serial.println(found ? "" : " none");
}

void handleEvent(const SensorEvent& ev) {
  const char* src = sourceName(ev.source);
  switch (ev.type) {
    case EventType::Next:
      if (ev.suppressed) { logEvent("NEXT detected (cal, %lums)", (unsigned long)ev.holdMs); return; }
      g_nav.next();
      logEvent("NEXT -> %u (%s, %lums)", (unsigned)(g_nav.index() + 1), src, (unsigned long)ev.holdMs);
      setStatus("NEXT PHRASE", 1200);
      break;
    case EventType::Select: {
      if (ev.suppressed) { logEvent("SELECT detected (cal, %lums)", (unsigned long)ev.holdMs); return; }
      uint8_t i = g_nav.index();
      if (link::selectBusy()) {
        logEvent("SELECT ignored: still sending");
        setStatus("BUSY SENDING", 1200);
        return;
      }
      link::sendSelect(i, g_cfg.audioTrack[i]);
      logEvent("SELECT %u (%s, %lums)", (unsigned)(i + 1), src, (unsigned long)ev.holdMs);
      setStatus("SENDING", 5000);
      break;
    }
    case EventType::EyeRejectedShort: logEvent("eye: short (%lums) ignored", (unsigned long)ev.holdMs); break;
    case EventType::EyeRejectedLong: logEvent("eye: too long, ignored"); break;
    case EventType::JawRejectedShort: logEvent("jaw: short (%lums) ignored", (unsigned long)ev.holdMs); break;
    case EventType::JawRejectedLong: logEvent("jaw: too long, ignored"); break;
  }
}

void handleTxResult(const link::TxResult& r) {
  if (r.kind != link::CmdKind::Select) {
    logEvent("%s %s", r.kind == link::CmdKind::Volume ? "VOL" : "PING",
             r.delivered ? ackStatusName(r.ack) : r.failReason);
    return;
  }
  if (!r.delivered) {
    logEvent("SEND FAILED: %s", r.failReason);
    setStatus(strcmp(r.failReason, "speaker offline") == 0 ? "SPEAKER OFFLINE" : "SEND FAILED", timing::kStatusHoldMs);
    return;
  }
  logEvent("ACK %s seq %lu %lums", ackStatusName(r.ack), (unsigned long)r.seq, (unsigned long)r.rttMs);
  switch (r.ack) {
    case AckStatus::Playing: setStatus("SENT SUCCESSFULLY", timing::kStatusHoldMs); break;
    case AckStatus::NoAudio: setStatus("SENT - NO AUDIO", timing::kStatusHoldMs); break;
    case AckStatus::AudioError: setStatus("SPEAKER ERROR", timing::kStatusHoldMs); break;
    case AckStatus::BadPhrase: setStatus("NO AUDIO FOR PHRASE", timing::kStatusHoldMs); break;
    default: setStatus("SENT (CHECK SPK)", timing::kStatusHoldMs); break;
  }
}

const char* idleStatus(const SensorTelemetry& t, const CalStats& cal) {
  if (cal.active) return "CALIBRATING";
  if (g_cfg.jawEnabled && (t.jawLeadOffPlus || t.jawLeadOffMinus)) return "JAW LEADS OFF";
  if ((g_cfg.jawEnabled && t.jawSaturated) || (g_cfg.eyeEnabled && t.eyeSaturated)) return "SENSOR ERROR";
  if (!link::status().speakerOnline) return "SPEAKER OFFLINE";
  return "SYSTEM READY";
}

void updateDisplay(uint32_t now) {
  if (now - g_lastDisplay < timing::kDisplayPeriodMs) return;
  g_lastDisplay = now;
  SensorTelemetry t;
  sensors::telemetry(t);
  CalStats cal;
  sensors::calStats(cal);
  const link::Status& ls = link::status();
  display::Model m;
  m.apClients = WiFi.softAPgetStationNum();
  m.speakerOnline = ls.speakerOnline;
  m.speakerAudio = ls.audioState == (uint8_t)AudioState::Ready || ls.audioState == (uint8_t)AudioState::Playing;
  m.jawLeadOff = t.jawLeadOffPlus || t.jawLeadOffMinus;
  m.eyeOk = g_cfg.eyeEnabled && !t.eyeSaturated;
  m.jawOk = g_cfg.jawEnabled && !m.jawLeadOff && !t.jawSaturated;
  m.calibrating = cal.active;
  m.phrase = g_cfg.phrases[g_nav.index()];
  m.index = g_nav.index();
  m.count = g_nav.count();
  m.eyeLevel = t.eye.threshold > 0 ? t.eye.snap.activation / t.eye.threshold : 0;
  m.jawLevel = t.jaw.threshold > 0 ? t.jaw.snap.activation / t.jaw.threshold : 0;
  m.eyeState = (uint8_t)t.eye.snap.state;
  m.jawState = (uint8_t)t.jaw.snap.state;
  // Live feedback while a hold is in progress, so the user knows when to release.
  static char live[24];
  if (now >= g_statusUntil) {
    if (t.jaw.snap.state == DetState::Active || t.jaw.snap.state == DetState::Release) m.message = "SELECTING...";
    else if (t.eye.snap.state == DetState::Active || t.eye.snap.state == DetState::Release) m.message = "RELEASE FOR NEXT";
    else m.message = idleStatus(t, cal);
    strncpy(live, m.message, sizeof live - 1);
    live[sizeof live - 1] = '\0';
    strncpy(g_status, live, sizeof g_status - 1);
  } else {
    m.message = g_status;
  }
  display::render(m);
}

void printStatus() {
  SensorTelemetry t;
  sensors::telemetry(t);
  const link::Status& ls = link::status();
  Serial.printf("[status] up %lus rate %.1fHz ovr %lu | eye raw %.0f base %.0f act %.0f %s | "
                "jaw raw %.0f env %.0f %s LO%c%c | phrase %u/%u | spk %s rssi %ld | %s\n",
                (unsigned long)(millis() / 1000), t.rateHz, (unsigned long)t.overruns, t.eye.snap.raw,
                t.eye.snap.baseline, t.eye.snap.activation, detStateName(t.eye.snap.state), t.jaw.snap.raw,
                t.jaw.snap.activation, detStateName(t.jaw.snap.state), t.jawLeadOffPlus ? '+' : '.',
                t.jawLeadOffMinus ? '-' : '.', (unsigned)(g_nav.index() + 1), (unsigned)g_nav.count(),
                ls.speakerOnline ? ls.speakerIp.toString().c_str() : "offline", (long)ls.speakerRssi, g_status);
}

void serialCommand(const char* cmd) {
  if (!strcmp(cmd, "help")) {
    Serial.println("commands: status | plot eye | plot jaw | plot off | next | select | i2c | config | ping | reboot");
  } else if (!strcmp(cmd, "status")) printStatus();
  else if (!strcmp(cmd, "plot eye")) g_plot = PlotMode::Eye;
  else if (!strcmp(cmd, "plot jaw")) g_plot = PlotMode::Jaw;
  else if (!strcmp(cmd, "plot off")) g_plot = PlotMode::Off;
  else if (!strcmp(cmd, "next")) sensors::inject(EventType::Next, EventSource::SerialConsole);
  else if (!strcmp(cmd, "select")) sensors::inject(EventType::Select, EventSource::SerialConsole);
  else if (!strcmp(cmd, "i2c")) i2cScan();
  else if (!strcmp(cmd, "ping")) link::sendPing();
  else if (!strcmp(cmd, "reboot")) scheduleReboot(200);
  else if (!strcmp(cmd, "config")) {
    Serial.printf("[config] %s%s\n", g_report, g_dirty ? " (unsaved changes)" : "");
    Serial.printf("  eye thr %.0f rel %.0f min %lu max %lu relMs %lu cool %lu pol %d\n", g_cfg.eye.detector.threshold,
                  g_cfg.eye.detector.releaseThreshold, (unsigned long)g_cfg.eye.detector.minActiveMs,
                  (unsigned long)g_cfg.eye.detector.maxActiveMs, (unsigned long)g_cfg.eye.detector.releaseMs,
                  (unsigned long)g_cfg.eye.detector.cooldownMs, g_cfg.eye.polarity);
    Serial.printf("  jaw thr %.0f rel %.0f min %lu max %lu relMs %lu cool %lu env %.0f\n", g_cfg.jaw.detector.threshold,
                  g_cfg.jaw.detector.releaseThreshold, (unsigned long)g_cfg.jaw.detector.minActiveMs,
                  (unsigned long)g_cfg.jaw.detector.maxActiveMs, (unsigned long)g_cfg.jaw.detector.releaseMs,
                  (unsigned long)g_cfg.jaw.detector.cooldownMs, g_cfg.jaw.envelopeTauMs);
  } else if (*cmd) Serial.printf("unknown command '%s' (type help)\n", cmd);
}

void pollSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      g_serialLine[g_serialLen] = '\0';
      serialCommand(g_serialLine);
      g_serialLen = 0;
    } else if (g_serialLen < sizeof g_serialLine - 1) {
      g_serialLine[g_serialLen++] = c;
    }
  }
}

void serialPlot(uint32_t now) {
  if (g_plot == PlotMode::Off || now - g_lastPlot < timing::kSerialPlotPeriodMs) return;
  g_lastPlot = now;
  SensorTelemetry t;
  sensors::telemetry(t);
  // Arduino IDE 2 Serial Plotter "label:value" format.
  if (g_plot == PlotMode::Eye)
    Serial.printf("eyeRaw:%.0f,eyeFilt:%.1f,eyeBase:%.1f,eyeThrAbs:%.1f\n", t.eye.snap.raw, t.eye.snap.filtered,
                  t.eye.snap.baseline, t.eye.snap.baseline + t.eye.threshold * g_cfg.eye.polarity);
  else
    Serial.printf("jawRaw:%.0f,jawBase:%.1f,jawEnv:%.1f,jawThr:%.1f\n", t.jaw.snap.raw, t.jaw.snap.baseline,
                  t.jaw.snap.activation, t.jaw.threshold);
}
}  // namespace

// ------------------------------------------------------------------ public API
const NcConfig& config() { return g_cfg; }
const char* configReport() { return g_report; }
bool configDirty() { return g_dirty; }
uint8_t phraseIndex() { return g_nav.index(); }
const char* statusText() { return g_status; }
uint32_t bootId() { return g_bootId; }

void setStatus(const char* msg, uint32_t holdMs) {
  strncpy(g_status, msg, sizeof g_status - 1);
  g_status[sizeof g_status - 1] = '\0';
  g_statusUntil = millis() + holdMs;
}

bool applyConfig(const NcConfig& c, bool persist, char* err, size_t n) {
  if (!configValidate(c, err, n)) return false;
  bool volChanged = c.speakerVolume != g_cfg.speakerVolume;
  g_cfg = c;
  g_nav.setCount(g_cfg.phraseCount);
  sensors::applyConfig(g_cfg);
  if (volChanged) link::sendVolume(g_cfg.speakerVolume);
  g_dirty = true;
  if (persist) {
    if (!store::save(g_cfg)) { snprintf(err, n, "Applied, but saving to flash failed"); return false; }
    g_dirty = false;
    snprintf(g_report, sizeof g_report, "Saved to flash");
  }
  return true;
}

bool saveConfig() {
  if (!store::save(g_cfg)) return false;
  g_dirty = false;
  snprintf(g_report, sizeof g_report, "Saved to flash");
  return true;
}

void restoreDefaults(bool persist) {
  NcConfig d;
  configDefaults(d);
  char err[96];
  applyConfig(d, false, err, sizeof err);
  if (persist) {
    store::clearSaved();
    store::save(g_cfg);
    g_dirty = false;
    snprintf(g_report, sizeof g_report, "Defaults restored and saved (previous calibration erased)");
  } else {
    snprintf(g_report, sizeof g_report, "Defaults applied (not saved)");
  }
}

void reloadSaved() {
  NcConfig c;
  store::load(c, g_report, sizeof g_report);
  char err[96];
  applyConfig(c, false, err, sizeof err);
  g_dirty = false;
}

bool setApPassword(const char* pw, char* err, size_t n) {
  if (!apPasswordValid(pw)) { snprintf(err, n, "Password must be 8..63 printable ASCII characters"); return false; }
  if (!store::saveApPassword(pw)) { snprintf(err, n, "Could not save password"); return false; }
  return true;
}

void scheduleReboot(uint32_t delayMs) { g_rebootAt = millis() + delayMs; if (!g_rebootAt) g_rebootAt = 1; }

size_t recentEvents(LoggedEvent* out, size_t max) {
  size_t n = 0;
  for (size_t i = 0; i < g_logCount && n < max; i++) out[n++] = g_log[(g_logHead + g_logCount - 1 - i) % kEventLog];
  return n;  // newest first
}

bool playPhraseManually(uint8_t index) {
  if (index >= g_cfg.phraseCount || link::selectBusy()) return false;
  logEvent("manual play %u (dashboard)", (unsigned)(index + 1));
  setStatus("SENDING", 5000);
  return link::sendSelect(index, g_cfg.audioTrack[index]);
}

bool setVolume(uint8_t vol, bool persist) {
  NcConfig c = g_cfg;
  c.speakerVolume = vol;
  char err[96];
  return applyConfig(c, persist, err, sizeof err);
}

void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println();
  Serial.println("NeuroCraft Main ESP32 (User Unit) starting");

  store::load(g_cfg, g_report, sizeof g_report);
  Serial.printf("[config] %s\n", g_report);
  g_nav.setCount(g_cfg.phraseCount);

  bool oled = display::begin();
  i2cScan();
  Serial.printf("[oled] %s at 0x%02X\n", oled ? "found" : "NOT FOUND (continuing without display)", hw::kOledI2cAddress);
  display::splash("NeuroCraft", "starting...");

  if (!sensors::begin(g_cfg)) Serial.println("[sensors] ERROR: could not start sampling task");

  startAccessPoint();
  g_bootId = esp_random();  // RF is on, so this is a hardware random number
  if (!g_bootId) g_bootId = 1;
  link::begin(g_bootId);
  web::begin();
  Serial.printf("[link] boot id %08lX, UDP port %u\n", (unsigned long)g_bootId, kUdpPort);
  Serial.println("Type 'help' for serial commands.");
  setStatus("SYSTEM READY", 1500);
}

void loop() {
  const uint32_t now = millis();
  SensorEvent ev;
  while (sensors::pollEvent(ev)) handleEvent(ev);
  link::update(now);
  link::TxResult r;
  while (link::pollResult(r)) handleTxResult(r);
  web::handle();
  pollSerial();
  serialPlot(now);
  updateDisplay(now);
  if (now - g_lastDiag >= 10000) {
    g_lastDiag = now;
    if (g_plot == PlotMode::Off) printStatus();
  }
  if (g_rebootAt && (int32_t)(now - g_rebootAt) >= 0) {
    Serial.println("Rebooting...");
    delay(100);
    ESP.restart();
  }
}

}  // namespace app
}  // namespace nc
