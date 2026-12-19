// Host-side unit tests for NeuroCraft shared code (signal processing, protocol,
// configuration validation, phrase navigation). These run on a PC with g++;
// they test SOFTWARE LOGIC ONLY using synthetic inputs. They are not evidence
// of sensor behaviour on real hardware.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "shared/nc_signal.h"
#include "shared/nc_protocol.h"
#include "../../firmware/Main_ESP32_UserUnit/src/nc_config.h"
#include "../../firmware/Main_ESP32_UserUnit/src/phrase_navigator.h"

static int g_fail = 0, g_pass = 0;
#define CHECK(cond)                                                     \
  do {                                                                  \
    if (cond) { g_pass++; }                                             \
    else { g_fail++; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
  } while (0)

using namespace nc;

// Feeds a piecewise-constant activation sequence at 2 ms steps and collects results.
struct Seg { float value; uint32_t ms; };
static std::vector<DetResult> run(EventDetector& d, const std::vector<Seg>& segs, uint32_t& t) {
  std::vector<DetResult> out;
  for (auto& s : segs)
    for (uint32_t i = 0; i < s.ms; i += 2) {
      DetResult r = d.update(s.value, t);
      if (r != DetResult::None) out.push_back(r);
      t += 2;
    }
  return out;
}

static DetectorParams params() {
  DetectorParams p;
  p.threshold = 100; p.releaseThreshold = 50;
  p.minActiveMs = 500; p.maxActiveMs = 3000; p.releaseMs = 40; p.cooldownMs = 800;
  return p;
}

static void testDetector() {
  uint32_t t = 1000;
  { // short pulse (natural blink) is rejected, no event
    EventDetector d; d.configure(params());
    auto r = run(d, {{0, 100}, {200, 200}, {0, 200}}, t);
    CHECK(r.size() == 1 && r[0] == DetResult::RejectedShort);
    CHECK(d.state() == DetState::Idle);
  }
  { // intentional hold -> exactly one event on release, then cooldown
    EventDetector d; d.configure(params());
    auto r = run(d, {{0, 100}, {200, 800}, {0, 100}}, t);
    CHECK(r.size() == 1 && r[0] == DetResult::Event);
    CHECK(d.state() == DetState::Cooldown);
    CHECK(d.lastHoldMs() >= 790 && d.lastHoldMs() <= 810);
  }
  { // sustained hold beyond max is rejected and produces no event on release
    EventDetector d; d.configure(params());
    auto r = run(d, {{200, 4000}, {0, 200}}, t);
    CHECK(r.size() == 1 && r[0] == DetResult::RejectedLong);
  }
  { // holding forever produces at most one result (no repeated triggers)
    EventDetector d; auto p = params(); p.maxActiveMs = 0; d.configure(p);
    auto r = run(d, {{200, 10000}}, t);
    CHECK(r.empty());
    CHECK(d.state() == DetState::Active);
    r = run(d, {{0, 100}}, t);
    CHECK(r.size() == 1 && r[0] == DetResult::Event);
  }
  { // brief dip shorter than releaseMs does not split the hold
    EventDetector d; d.configure(params());
    auto r = run(d, {{200, 600}, {0, 20}, {200, 400}, {0, 100}}, t);
    CHECK(r.size() == 1 && r[0] == DetResult::Event);
  }
  { // hysteresis: value between release and threshold keeps the hold alive
    EventDetector d; d.configure(params());
    auto r = run(d, {{200, 300}, {70, 400}, {0, 100}}, t);
    CHECK(r.size() == 1 && r[0] == DetResult::Event);
  }
  { // second hold inside cooldown is ignored; after cooldown it works
    EventDetector d; d.configure(params());
    auto r = run(d, {{200, 600}, {0, 100}, {200, 600}, {0, 100}}, t);
    CHECK(r.size() == 1);
    r = run(d, {{0, 1000}, {200, 600}, {0, 100}}, t);
    CHECK(r.size() == 1 && r[0] == DetResult::Event);
  }
  { // cooldown does not end while input is still active (re-arm needs release)
    EventDetector d; auto p = params(); p.cooldownMs = 0; p.releaseMs = 0; d.configure(p);
    auto r = run(d, {{200, 600}, {0, 4}, {200, 2000}}, t);
    // After the event the detector re-arms only on a low sample; the 2nd hold
    // starts at the 200 segment and stays active with no further results.
    CHECK(r.size() == 1 && r[0] == DetResult::Event);
  }
  { // millis() wrap-around
    EventDetector d; d.configure(params());
    uint32_t tw = 0xFFFFFF00u;
    auto r = run(d, {{200, 800}, {0, 100}}, tw);
    CHECK(r.size() == 1 && r[0] == DetResult::Event);
  }
}

static void testEma() {
  Ema e; e.setAlpha(emaAlphaFromTau(100, 2));
  for (int i = 0; i < 2000; i++) e.update(1000);
  CHECK(std::fabs(e.value() - 1000) < 0.01);
  CHECK(emaAlphaFromTau(0, 2) == 1.0f);
  RunningStats s; for (int i = 1; i <= 5; i++) s.add((float)i);
  CHECK(s.count() == 5 && std::fabs(s.mean() - 3) < 1e-6 && s.min() == 1 && s.max() == 5);
  CHECK(std::fabs(s.stddev() - std::sqrt(2.5)) < 1e-5);
}

static void testEyeChannel() {
  EyeChannelParams p;
  p.smoothingTauMs = 10; p.baselineTauMs = 2000; p.polarity = 1; p.detector = params();
  EyeChannel ch; ch.configure(p, 2);
  uint32_t t = 0; int events = 0;
  auto feed = [&](float v, uint32_t ms) { for (uint32_t i = 0; i < ms; i += 2) { if (ch.update(v, t) == DetResult::Event) events++; t += 2; } };
  feed(1500, 3000);                       // settle baseline
  CHECK(std::fabs(ch.snapshot().baseline - 1500) < 1);
  feed(1700, 150); feed(1500, 500);       // natural blink: no event
  CHECK(events == 0);
  feed(1800, 900); feed(1500, 1500);      // intentional closure: one event
  CHECK(events == 1);
  CHECK(std::fabs(ch.snapshot().baseline - 1500) < 5);  // baseline not dragged up
  // inverted polarity: decrease triggers
  p.polarity = -1; ch.configure(p, 2); ch.resetFilters();
  feed(1500, 3000); feed(1200, 900); feed(1500, 1500);
  CHECK(events == 2);
}

static void testJawChannel() {
  JawChannelParams p; p.baselineTauMs = 1000; p.envelopeTauMs = 30;
  p.detector = params(); p.detector.threshold = 120; p.detector.releaseThreshold = 60;
  JawChannel ch; ch.configure(p, 2);
  uint32_t t = 0; int events = 0;
  auto feed = [&](float amp, uint32_t ms, bool lo = false) {
    for (uint32_t i = 0; i < ms; i += 2) {
      // synthetic square burst around mid-scale: +amp/-amp alternating every sample
      float v = 2048 + (((t / 2) % 2) ? amp : -amp);
      if (ch.update(v, lo, t) == DetResult::Event) events++;
      t += 2;
    }
  };
  feed(10, 3000);
  CHECK(ch.noiseFloor() < 20);
  feed(300, 800); feed(10, 1500);
  CHECK(events == 1);
  feed(300, 800, true); feed(10, 1500, true);   // lead-off: never triggers
  CHECK(events == 1);
}

static void testProtocol() {
  char buf[kMaxDatagram + 1];
  size_t n = buildSel(buf, sizeof buf, 0x1A2B3C4D, 17, 3, 3);
  CHECK(n > 0 && std::strncmp(buf, "NC1|SEL|1A2B3C4D|17|3|3|", 24) == 0);
  Message m; SelMsg s;
  CHECK(parse(buf, n, m) == ParseError::None);
  CHECK(decodeSel(m, s) && s.bootId == 0x1A2B3C4D && s.seq == 17 && s.phraseId == 3 && s.audioTrack == 3);

  // Corrupted byte -> CRC failure
  n = buildSel(buf, sizeof buf, 1, 2, 3, 4); buf[10] ^= 1;
  CHECK(parse(buf, n, m) == ParseError::BadCrc);
  // Wrong tag with valid CRC
  { char b2[64]; int k = std::snprintf(b2, sizeof b2, "XX1|SEL|00000001|1|1|1");
    uint16_t c = crc16Ccitt((const uint8_t*)b2, (size_t)k); k += std::snprintf(b2 + k, sizeof b2 - k, "|%04X", c);
    CHECK(parse(b2, (size_t)k, m) == ParseError::BadTag); }
  // CRC-16/CCITT-FALSE check value for "123456789" is 0x29B1
  CHECK(crc16Ccitt((const uint8_t*)"123456789", 9) == 0x29B1);

  // ACK round trip incl. negative detail
  n = buildAck(buf, sizeof buf, 0xDEADBEEF, 99, AckStatus::AudioError, -5);
  AckMsg a; CHECK(parse(buf, n, m) == ParseError::None && decodeAck(m, a));
  CHECK(a.bootId == 0xDEADBEEF && a.seq == 99 && a.status == AckStatus::AudioError && a.detail == -5);
  // HB round trip
  n = buildHb(buf, sizeof buf, 7, 8, 9, (uint8_t)AudioState::Ready, 20, -61);
  HbMsg h; CHECK(parse(buf, n, m) == ParseError::None && decodeHb(m, h));
  CHECK(h.speakerBootId == 7 && h.uptimeS == 9 && h.volume == 20 && h.rssi == -61);
  // VOL out of range rejected by decoder
  n = buildVol(buf, sizeof buf, 1, 1, 31); VolMsg v;
  CHECK(parse(buf, n, m) == ParseError::None && !decodeVol(m, v));
  // Track 0 is invalid
  n = buildSel(buf, sizeof buf, 1, 1, 1, 0);
  CHECK(parse(buf, n, m) == ParseError::None && !decodeSel(m, s));
  // Garbage / empty / oversize
  char g[] = "hello"; CHECK(parse(g, 5, m) != ParseError::None);
  CHECK(parse(buf, 0, m) == ParseError::TooLong);
  char big[400]; std::memset(big, 'A', sizeof big);
  CHECK(parse(big, 300, m) == ParseError::TooLong);
  // Strict numeric parsing
  uint32_t u; CHECK(!fieldU32("12a", u) && !fieldU32("", u) && fieldU32("4294967295", u) && !fieldU32("4294967296", u));
  int32_t i; CHECK(fieldI32("-2147483648", i) && i == INT32_MIN && !fieldI32("2147483648", i));
}

static void testDuplicateFilter() {
  DuplicateFilter f;
  CHECK(!f.seenBefore(1, 10));
  CHECK(f.seenBefore(1, 10));
  f.setResult(10, AckStatus::Playing);
  AckStatus st; CHECK(f.resultFor(10, st) && st == AckStatus::Playing);
  CHECK(!f.seenBefore(2, 10));       // new main boot id: same seq is new
  for (uint32_t s = 100; s < 100 + DuplicateFilter::kDepth; s++) f.seenBefore(2, s);
  CHECK(!f.seenBefore(2, 10));       // aged out of the window
}

static void testConfig() {
  NcConfig c; configDefaults(c);
  char err[96];
  CHECK(configValidate(c, err, sizeof err));
  NcConfig b = c; b.eye.detector.releaseThreshold = b.eye.detector.threshold;  // no hysteresis
  CHECK(!configValidate(b, err, sizeof err));
  b = c; b.eye.detector.maxActiveMs = b.eye.detector.minActiveMs;            // max must exceed min
  CHECK(!configValidate(b, err, sizeof err));
  b = c; b.eye.detector.maxActiveMs = 0; CHECK(configValidate(b, err, sizeof err));  // 0 = unlimited
  b = c; b.eye.polarity = 0; CHECK(!configValidate(b, err, sizeof err));
  b = c; b.phraseCount = 0; CHECK(!configValidate(b, err, sizeof err));
  b = c; b.speakerVolume = 31; CHECK(!configValidate(b, err, sizeof err));
  b = c; b.audioTrack[0] = 0; CHECK(!configValidate(b, err, sizeof err));
  b = c; std::strcpy(b.phrases[0], ""); CHECK(!configValidate(b, err, sizeof err));
  b = c; b.jaw.envelopeTauMs = -1; CHECK(!configValidate(b, err, sizeof err));
  CHECK(c.phraseCount == 6 && std::strcmp(c.phrases[0], "I need water") == 0 && c.audioTrack[5] == 6);
  CHECK(apPasswordValid("abcdefgh") && !apPasswordValid("short") && !apPasswordValid(std::string(64, 'a').c_str()));
}

static void testNavigator() {
  PhraseNavigator n; n.setCount(6);
  CHECK(n.index() == 0);
  for (int i = 0; i < 5; i++) n.next();
  CHECK(n.index() == 5);
  n.next(); CHECK(n.index() == 0);  // circular
  n.next(); n.next(); n.setCount(2); CHECK(n.index() == 0);  // clamps when list shrinks
  n.setCount(0); n.next(); CHECK(n.index() == 0);
}

int main() {
  testEma();
  testDetector();
  testEyeChannel();
  testJawChannel();
  testProtocol();
  testDuplicateFilter();
  testConfig();
  testNavigator();
  std::printf("%d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
