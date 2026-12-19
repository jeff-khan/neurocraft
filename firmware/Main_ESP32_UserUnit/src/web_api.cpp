#include "web_api.h"

#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <stdlib.h>

#include "app.h"
#include "board_config.h"
#include "dashboard_html.h"
#include "sensors.h"
#include "speaker_link.h"

namespace nc {
namespace web {

namespace {
WebServer g_server(80);

// ---------------------------------------------------------------- JSON helpers
class Json {
 public:
  explicit Json(size_t reserve) { s_.reserve(reserve); }
  void raw(const char* t) { s_ += t; }
  void key(const char* k) { comma(); s_ += '"'; s_ += k; s_ += "\":"; first_ = false; }
  void obj(const char* k) { key(k); s_ += '{'; first_ = true; }
  void arr(const char* k) { key(k); s_ += '['; first_ = true; }
  void open() { s_ += '{'; first_ = true; }
  void close() { s_ += '}'; first_ = false; }
  void closeArr() { s_ += ']'; first_ = false; }
  void num(const char* k, float v, int dec = 1) { key(k); char b[24]; snprintf(b, sizeof b, "%.*f", dec, (double)v); s_ += b; }
  void num(const char* k, long v) { key(k); s_ += String(v); }
  void unum(const char* k, unsigned long v) { key(k); s_ += String(v); }
  void boolean(const char* k, bool v) { key(k); s_ += v ? "true" : "false"; }
  void str(const char* k, const char* v) { key(k); quote(v); }
  void elem(long v) { comma(); s_ += String(v); first_ = false; }
  void elemStr(const char* v) { comma(); quote(v); first_ = false; }
  void openElem() { comma(); s_ += '{'; first_ = true; }
  String& out() { return s_; }

 private:
  void comma() { if (!first_) s_ += ','; }
  void quote(const char* v) {
    s_ += '"';
    for (const char* p = v; *p; p++) {
      char c = *p;
      if (c == '"' || c == '\\') { s_ += '\\'; s_ += c; }
      else if ((unsigned char)c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); s_ += b; }
      else s_ += c;
    }
    s_ += '"';
  }
  String s_;
  bool first_ = true;
};

void sendJson(int code, Json& j) {
  g_server.sendHeader("Cache-Control", "no-store");
  g_server.send(code, "application/json", j.out());
}

void sendOk(const char* msg = "ok") {
  Json j(64);
  j.open(); j.boolean("ok", true); j.str("message", msg); j.close();
  sendJson(200, j);
}

void sendError(int code, const char* msg) {
  Json j(128);
  j.open(); j.boolean("ok", false); j.str("error", msg); j.close();
  sendJson(code, j);
}

// Strict numeric argument parsing. Returns false if present but malformed.
bool argFloat(const char* name, float& out, bool& present) {
  present = g_server.hasArg(name);
  if (!present) return true;
  String v = g_server.arg(name);
  char* end = nullptr;
  float f = strtof(v.c_str(), &end);
  if (v.length() == 0 || !end || *end != '\0' || isnan(f) || isinf(f)) return false;
  out = f;
  return true;
}
bool argU32(const char* name, uint32_t& out, bool& present) {
  float f = 0;
  if (!argFloat(name, f, present)) return false;
  if (!present) return true;
  if (f < 0 || f > 4.0e9f || f != (float)(uint32_t)f) return false;
  out = (uint32_t)f;
  return true;
}
bool argBool(const char* name, bool& out) {
  if (!g_server.hasArg(name)) return true;
  String v = g_server.arg(name);
  if (v == "1" || v == "true") out = true;
  else if (v == "0" || v == "false") out = false;
  else return false;
  return true;
}

const char* chName(Channel c) { return c == Channel::Eye ? "eye" : "jaw"; }
bool parseChannel(Channel& c) {
  String v = g_server.arg("ch");
  if (v == "eye") { c = Channel::Eye; return true; }
  if (v == "jaw") { c = Channel::Jaw; return true; }
  return false;
}

void detectorJson(Json& j, const DetectorParams& d) {
  j.num("thr", d.threshold, 0); j.num("rel", d.releaseThreshold, 0);
  j.unum("min", d.minActiveMs); j.unum("max", d.maxActiveMs);
  j.unum("relMs", d.releaseMs); j.unum("cool", d.cooldownMs);
}

// ---------------------------------------------------------------- handlers
void handleRoot() {
  g_server.sendHeader("Content-Encoding", "gzip");
  g_server.sendHeader("Cache-Control", "no-cache");
  g_server.send_P(200, "text/html", (const char*)kDashboardHtmlGz, kDashboardHtmlGzLen);
}

void handleTelemetry() {
  SensorTelemetry t;
  sensors::telemetry(t);
  CalStats cal;
  sensors::calStats(cal);
  const link::Status& ls = link::status();
  const NcConfig& c = app::config();
  uint32_t since = 0;
  if (g_server.hasArg("since")) since = (uint32_t)strtoul(g_server.arg("since").c_str(), nullptr, 10);
  static HistorySample hist[64];
  uint32_t latest = 0;
  size_t hn = sensors::history(since, hist, 64, latest);

  Json j(2600 + hn * 60);
  j.open();
  j.unum("up", millis() / 1000);
  j.unum("heap", ESP.getFreeHeap());
  j.num("rate", t.rateHz, 1);
  j.unum("ovr", t.overruns);
  j.str("status", app::statusText());
  j.boolean("dirty", app::configDirty());

  j.obj("eye");
  j.boolean("en", c.eyeEnabled);
  j.num("raw", t.eye.snap.raw, 0); j.num("filt", t.eye.snap.filtered); j.num("base", t.eye.snap.baseline);
  j.num("dev", t.eye.snap.deviation); j.num("act", t.eye.snap.activation);
  j.num("thr", t.eye.threshold, 0); j.num("rel", t.eye.release, 0);
  j.str("state", detStateName(t.eye.snap.state)); j.unum("hold", t.eye.holdMs);
  j.boolean("sat", t.eyeSaturated); j.boolean("flat", t.eyeFlat);
  j.unum("events", t.eyeEvents); j.unum("rejected", t.eyeRejected);
  j.close();

  j.obj("jaw");
  j.boolean("en", c.jawEnabled);
  j.num("raw", t.jaw.snap.raw, 0); j.num("base", t.jaw.snap.baseline); j.num("dev", t.jaw.snap.deviation);
  j.num("env", t.jaw.snap.activation); j.num("thr", t.jaw.threshold, 0); j.num("rel", t.jaw.release, 0);
  j.str("state", detStateName(t.jaw.snap.state)); j.unum("hold", t.jaw.holdMs);
  j.boolean("loP", t.jawLeadOffPlus); j.boolean("loM", t.jawLeadOffMinus);
  j.boolean("sat", t.jawSaturated); j.num("noise", t.jawNoise);
  j.unum("events", t.jawEvents); j.unum("rejected", t.jawRejected);
  j.close();

  j.obj("phrase");
  j.unum("i", app::phraseIndex()); j.unum("n", c.phraseCount);
  j.str("text", c.phrases[app::phraseIndex()]);
  j.close();

  j.obj("spk");
  j.boolean("known", ls.speakerKnown); j.boolean("online", ls.speakerOnline);
  j.str("ip", ls.speakerKnown ? ls.speakerIp.toString().c_str() : "");
  j.unum("age", ls.lastHbAgeMs); j.num("rssi", (long)ls.speakerRssi);
  j.str("audio", audioStateName(ls.audioState)); j.unum("vol", ls.volume);
  j.unum("up", ls.speakerUptimeS); j.unum("restarts", ls.speakerRestarts);
  j.close();

  j.obj("tx");
  j.str("state", link::txStateName(ls.selectState)); j.str("ack", ackStatusName(ls.lastAck));
  j.boolean("spoken", ls.lastSelectSpoken); j.unum("phrase", ls.lastPhraseIndex);
  j.unum("seq", ls.lastSeq); j.unum("rtt", ls.lastRttMs);
  j.unum("rttMin", ls.rttMinMs); j.unum("rttMax", ls.rttMaxMs);
  j.num("rttAvg", ls.acked ? (float)ls.rttSumMs / (float)ls.acked : 0.0f, 1);
  j.unum("sent", ls.sent); j.unum("acked", ls.acked); j.unum("failed", ls.failed);
  j.unum("retries", ls.retries); j.unum("bad", ls.badPackets);
  j.close();

  j.obj("ap"); j.unum("clients", WiFi.softAPgetStationNum()); j.close();

  j.obj("cal");
  j.boolean("active", cal.active); j.str("ch", chName(cal.ch)); j.unum("n", cal.n); j.unum("dur", cal.durationMs);
  j.num("min", cal.actMin); j.num("max", cal.actMax); j.num("mean", cal.actMean); j.num("std", cal.actStd);
  j.num("fmean", cal.filtMean); j.num("fstd", cal.filtStd); j.unum("events", cal.eventsSeen);
  j.close();

  j.obj("hist");
  j.unum("seq", latest);
  j.arr("eyeF"); for (size_t i = 0; i < hn; i++) j.elem(hist[i].eyeFilt); j.closeArr();
  j.arr("eyeB"); for (size_t i = 0; i < hn; i++) j.elem(hist[i].eyeBase); j.closeArr();
  j.arr("eyeA"); for (size_t i = 0; i < hn; i++) j.elem(hist[i].eyeAct); j.closeArr();
  j.arr("jawR"); for (size_t i = 0; i < hn; i++) j.elem(hist[i].jawRaw); j.closeArr();
  j.arr("jawE"); for (size_t i = 0; i < hn; i++) j.elem(hist[i].jawEnv); j.closeArr();
  j.close();

  app::LoggedEvent evs[12];
  size_t en = app::recentEvents(evs, 12);
  j.arr("log");
  for (size_t i = 0; i < en; i++) {
    j.openElem(); j.unum("ms", evs[i].ms); j.str("t", evs[i].text); j.close();
  }
  j.closeArr();
  j.close();
  sendJson(200, j);
}

void handleGetConfig() {
  const NcConfig& c = app::config();
  Json j(2048);
  j.open();
  j.str("report", app::configReport());
  j.boolean("dirty", app::configDirty());
  j.obj("eye");
  detectorJson(j, c.eye.detector);
  j.num("smooth", c.eye.smoothingTauMs, 0); j.num("base", c.eye.baselineTauMs, 0);
  j.boolean("adapt", c.eye.adaptBaseline); j.num("pol", (long)c.eye.polarity); j.boolean("en", c.eyeEnabled);
  j.close();
  j.obj("jaw");
  detectorJson(j, c.jaw.detector);
  j.num("base", c.jaw.baselineTauMs, 0); j.num("env", c.jaw.envelopeTauMs, 0);
  j.boolean("adapt", c.jaw.adaptBaseline); j.boolean("en", c.jawEnabled);
  j.close();
  j.unum("vol", c.speakerVolume);
  j.arr("phrases");
  for (uint8_t i = 0; i < c.phraseCount; i++) {
    j.openElem(); j.unum("id", i + 1); j.str("text", c.phrases[i]); j.unum("track", c.audioTrack[i]); j.close();
  }
  j.closeArr();
  j.obj("limits");
  j.unum("maxPhrases", kMaxPhrases); j.unum("phraseLen", kPhraseLen);
  j.close();
  j.str("ssid", net::kApSsid);
  j.close();
  sendJson(200, j);
}

// Applies any subset of detector fields from form args. Returns false on a malformed value.
bool readDetector(const char* pre, DetectorParams& d, char* bad, size_t badLen) {
  struct F { const char* suffix; float* f; uint32_t* u; } fields[] = {
      {"Thr", &d.threshold, nullptr},      {"Rel", &d.releaseThreshold, nullptr},
      {"Min", nullptr, &d.minActiveMs},    {"Max", nullptr, &d.maxActiveMs},
      {"RelMs", nullptr, &d.releaseMs},    {"Cool", nullptr, &d.cooldownMs},
  };
  for (auto& f : fields) {
    char name[16];
    snprintf(name, sizeof name, "%s%s", pre, f.suffix);
    bool present;
    bool ok = f.f ? argFloat(name, *f.f, present) : argU32(name, *f.u, present);
    if (!ok) { snprintf(bad, badLen, "Invalid number for %s", name); return false; }
  }
  return true;
}

void handlePostConfig() {
  NcConfig c = app::config();
  char err[96];
  bool present;
  if (!readDetector("eye", c.eye.detector, err, sizeof err) || !readDetector("jaw", c.jaw.detector, err, sizeof err))
    return sendError(400, err);
  if (!argFloat("eyeSmooth", c.eye.smoothingTauMs, present)) return sendError(400, "Invalid eyeSmooth");
  if (!argFloat("eyeBase", c.eye.baselineTauMs, present)) return sendError(400, "Invalid eyeBase");
  if (!argFloat("jawBase", c.jaw.baselineTauMs, present)) return sendError(400, "Invalid jawBase");
  if (!argFloat("jawEnv", c.jaw.envelopeTauMs, present)) return sendError(400, "Invalid jawEnv");
  float pol = c.eye.polarity;
  if (!argFloat("eyePol", pol, present) || (pol != 1 && pol != -1)) return sendError(400, "eyePol must be 1 or -1");
  c.eye.polarity = (int8_t)pol;
  if (!argBool("eyeAdapt", c.eye.adaptBaseline) || !argBool("jawAdapt", c.jaw.adaptBaseline) ||
      !argBool("eyeEn", c.eyeEnabled) || !argBool("jawEn", c.jawEnabled))
    return sendError(400, "Boolean fields must be 0 or 1");
  uint32_t vol = c.speakerVolume;
  if (!argU32("vol", vol, present) || vol > 30) return sendError(400, "Volume must be 0..30");
  c.speakerVolume = (uint8_t)vol;
  bool persist = g_server.arg("save") == "1";
  if (!app::applyConfig(c, persist, err, sizeof err)) return sendError(400, err);
  sendOk(persist ? "Applied and saved" : "Applied (not saved yet)");
}

void handlePhrases() {
  NcConfig c = app::config();
  bool present;
  uint32_t count = 0;
  if (!argU32("count", count, present) || !present || count < 1 || count > kMaxPhrases)
    return sendError(400, "count must be 1..16");
  c.phraseCount = (uint8_t)count;
  for (uint8_t i = 0; i < count; i++) {
    char k[8];
    snprintf(k, sizeof k, "p%u", i);
    if (!g_server.hasArg(k)) return sendError(400, "Missing phrase text");
    String v = g_server.arg(k);
    v.trim();
    if (v.length() == 0 || v.length() > kPhraseLen) return sendError(400, "Each phrase must be 1..40 characters");
    strncpy(c.phrases[i], v.c_str(), kPhraseLen);
    c.phrases[i][kPhraseLen] = '\0';
    snprintf(k, sizeof k, "t%u", i);
    uint32_t trk = c.audioTrack[i];
    if (!argU32(k, trk, present) || trk < 1 || trk > 255) return sendError(400, "Audio track must be 1..255");
    c.audioTrack[i] = (uint16_t)trk;
  }
  char err[96];
  bool persist = g_server.arg("save") == "1";
  if (!app::applyConfig(c, persist, err, sizeof err)) return sendError(400, err);
  sendOk("Phrase text updated. Audio files on the speaker are NOT changed by this.");
}

void handleConfigAction() {
  String a = g_server.arg("action");
  if (a == "save") { if (!app::saveConfig()) return sendError(500, "Saving to flash failed"); return sendOk("Saved to flash"); }
  if (a == "defaults") { app::restoreDefaults(g_server.arg("save") == "1"); return sendOk(app::configReport()); }
  if (a == "reload") { app::reloadSaved(); return sendOk(app::configReport()); }
  sendError(400, "action must be save, defaults or reload");
}

void handleCalibrate() {
  String a = g_server.arg("action");
  Channel ch = Channel::Eye;
  if (a == "stop") { sensors::calStop(); return sendOk("Calibration recording stopped"); }
  if (!parseChannel(ch)) return sendError(400, "ch must be eye or jaw");
  if (a == "start") { sensors::calStart(ch); return sendOk("Recording; events are suppressed while recording"); }
  if (a == "capture") { sensors::captureBaseline(ch); return sendOk("Baseline captured from the last ~0.5 s"); }
  if (a == "reset") { sensors::resetBaseline(ch); return sendOk("Filters and baseline re-initialised"); }
  sendError(400, "action must be start, stop, capture or reset");
}

void handleTest() {
  String e = g_server.arg("event");
  if (e == "next") return sensors::inject(EventType::Next, EventSource::Dashboard) ? sendOk("NEXT injected") : sendError(503, "Event queue full");
  if (e == "select") return sensors::inject(EventType::Select, EventSource::Dashboard) ? sendOk("SELECT injected") : sendError(503, "Event queue full");
  sendError(400, "event must be next or select");
}

void handleSpeaker() {
  String a = g_server.arg("action");
  bool present;
  if (a == "ping") return link::sendPing() ? sendOk("Ping sent") : sendError(503, "Link busy");
  if (a == "play") {
    uint32_t id = 0;
    if (!argU32("id", id, present) || !present || id < 1 || id > app::config().phraseCount)
      return sendError(400, "id must be a phrase number");
    return app::playPhraseManually((uint8_t)(id - 1)) ? sendOk("Sent to speaker") : sendError(409, "A selection is still being sent");
  }
  if (a == "volume") {
    uint32_t v = 0;
    if (!argU32("value", v, present) || !present || v > 30) return sendError(400, "value must be 0..30");
    return app::setVolume((uint8_t)v, g_server.arg("save") == "1") ? sendOk("Volume sent") : sendError(500, "Failed");
  }
  sendError(400, "action must be ping, play or volume");
}

void handleWifi() {
  char err[96];
  String pw = g_server.arg("password");
  if (!app::setApPassword(pw.c_str(), err, sizeof err)) return sendError(400, err);
  sendOk("Saved. Update the Speaker Unit's secrets.h to match, then reboot both units.");
}

void handleReboot() {
  sendOk("Rebooting in 1 s");
  app::scheduleReboot(1000);
}

void handleNotFound() { sendError(404, "Not found"); }
}  // namespace

void begin() {
  g_server.on("/", HTTP_GET, handleRoot);
  g_server.on("/api/telemetry", HTTP_GET, handleTelemetry);
  g_server.on("/api/config", HTTP_GET, handleGetConfig);
  g_server.on("/api/config", HTTP_POST, handlePostConfig);
  g_server.on("/api/config/action", HTTP_POST, handleConfigAction);
  g_server.on("/api/phrases", HTTP_POST, handlePhrases);
  g_server.on("/api/calibrate", HTTP_POST, handleCalibrate);
  g_server.on("/api/test", HTTP_POST, handleTest);
  g_server.on("/api/speaker", HTTP_POST, handleSpeaker);
  g_server.on("/api/wifi", HTTP_POST, handleWifi);
  g_server.on("/api/reboot", HTTP_POST, handleReboot);
  g_server.onNotFound(handleNotFound);
  g_server.begin();
}

void handle() { g_server.handleClient(); }

}  // namespace web
}  // namespace nc
