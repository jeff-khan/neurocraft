#include "speaker_link.h"

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>

#include "board_config.h"

namespace nc {
namespace link {

namespace {
struct Pending {
  bool used = false;
  CmdKind kind;
  uint32_t seq;
  uint8_t phraseIndex;
  char buf[kMaxDatagram + 1];
  size_t len;
  uint8_t attempts;
  uint32_t firstMs, lastMs;
};

constexpr size_t kMaxPending = 4;
constexpr size_t kResultQueue = 8;

WiFiUDP g_udp;
uint32_t g_bootId = 0, g_seq = 0;
uint32_t g_lastHbMs = 0;
Pending g_pending[kMaxPending];
TxResult g_results[kResultQueue];
size_t g_resHead = 0, g_resCount = 0;
Status g_status;

void pushResult(const TxResult& r) {
  if (g_resCount == kResultQueue) {  // drop oldest
    g_resHead = (g_resHead + 1) % kResultQueue;
    g_resCount--;
  }
  g_results[(g_resHead + g_resCount) % kResultQueue] = r;
  g_resCount++;
}

void transmit(Pending& p, uint32_t now) {
  if (g_status.speakerKnown) {
    g_udp.beginPacket(g_status.speakerIp, kUdpPort);
    g_udp.write((const uint8_t*)p.buf, p.len);
    g_udp.endPacket();
  }
  if (p.attempts > 0) g_status.retries++;
  p.attempts++;
  p.lastMs = now;
}

void finish(Pending& p, bool delivered, AckStatus st, uint32_t now, const char* reason) {
  TxResult r{p.kind, p.seq, delivered, st, p.phraseIndex, now - p.firstMs, p.attempts, reason};
  if (delivered) {
    g_status.acked++;
    g_status.lastRttMs = r.rttMs;
    if (g_status.rttSumMs == 0 && g_status.rttMaxMs == 0) g_status.rttMinMs = r.rttMs;
    if (r.rttMs < g_status.rttMinMs) g_status.rttMinMs = r.rttMs;
    if (r.rttMs > g_status.rttMaxMs) g_status.rttMaxMs = r.rttMs;
    g_status.rttSumMs += r.rttMs;
  } else {
    g_status.failed++;
  }
  if (p.kind == CmdKind::Select) {
    g_status.selectState = delivered ? TxState::Delivered : TxState::Failed;
    g_status.lastAck = st;
    g_status.lastSelectSpoken = delivered && ackMeansSpoken(st);
  }
  pushResult(r);
  p.used = false;
}

Pending* allocate(CmdKind kind) {
  for (auto& p : g_pending)
    if (!p.used) {
      p = Pending();
      p.used = true;
      p.kind = kind;
      p.seq = ++g_seq;
      return &p;
    }
  return nullptr;
}

bool enqueue(Pending* p) {
  uint32_t now = millis();
  p->firstMs = now;
  p->attempts = 0;
  g_status.sent++;
  g_status.lastSeq = p->seq;
  if (!g_status.speakerKnown) {
    // Never learned the speaker's address: fail immediately instead of waiting.
    finish(*p, false, AckStatus::Ok, now, "speaker offline");
    return true;
  }
  transmit(*p, now);
  return true;
}

void handleDatagram(char* buf, size_t len, IPAddress from) {
  Message m;
  ParseError e = parse(buf, len, m);
  if (e != ParseError::None) { g_status.badPackets++; return; }
  if (m.type == MsgType::Hb) {
    HbMsg hb;
    if (!decodeHb(m, hb)) { g_status.badPackets++; return; }
    if (g_status.speakerKnown && hb.speakerBootId != g_status.speakerBootId) g_status.speakerRestarts++;
    g_status.speakerKnown = true;
    g_status.speakerIp = from;
    g_status.speakerBootId = hb.speakerBootId;
    g_status.speakerUptimeS = hb.uptimeS;
    g_status.speakerRssi = hb.rssi;
    g_status.audioState = hb.audioState;
    g_status.volume = hb.volume;
    g_status.hbCount++;
    g_lastHbMs = millis();
    return;
  }
  if (m.type == MsgType::Ack) {
    AckMsg a;
    if (!decodeAck(m, a) || a.bootId != g_bootId) { g_status.badPackets++; return; }
    AckStatus st = a.status;
    if (st == AckStatus::Duplicate && a.detail >= 0 && a.detail <= (int32_t)AckStatus::Invalid)
      st = (AckStatus)a.detail;  // speaker re-reports the original outcome
    for (auto& p : g_pending)
      if (p.used && p.seq == a.seq) { finish(p, true, st, millis(), nullptr); return; }
    return;  // late ACK for something already resolved: ignore
  }
  g_status.badPackets++;  // main unit does not accept SEL/VOL/PING
}
}  // namespace

const char* txStateName(TxState s) {
  switch (s) {
    case TxState::Idle: return "IDLE";
    case TxState::Sending: return "SENDING";
    case TxState::Delivered: return "DELIVERED";
    case TxState::Failed: return "FAILED";
  }
  return "?";
}

void begin(uint32_t bootId) {
  g_bootId = bootId;
  g_udp.begin(kUdpPort);
}

void update(uint32_t now) {
  char buf[kMaxDatagram + 1];
  for (int guard = 0; guard < 8; guard++) {  // bounded work per loop()
    int size = g_udp.parsePacket();
    if (size <= 0) break;
    IPAddress from = g_udp.remoteIP();
    if ((size_t)size >= kMaxDatagram) {
      g_udp.clear();
      g_status.badPackets++;
      continue;
    }
    int n = g_udp.read((uint8_t*)buf, kMaxDatagram);
    if (n <= 0) continue;
    handleDatagram(buf, (size_t)n, from);
  }

  g_status.lastHbAgeMs = g_status.speakerKnown ? now - g_lastHbMs : 0;
  g_status.speakerOnline = g_status.speakerKnown && g_status.lastHbAgeMs < net::kSpeakerHbTimeoutMs;

  for (auto& p : g_pending) {
    if (!p.used || now - p.lastMs < net::kRetryIntervalMs) continue;
    if (p.attempts >= net::kMaxAttempts) {
      finish(p, false, AckStatus::Ok, now, g_status.speakerOnline ? "no ack" : "speaker offline");
    } else {
      transmit(p, now);
    }
  }
}

bool selectBusy() {
  for (auto& p : g_pending)
    if (p.used && p.kind == CmdKind::Select) return true;
  return false;
}

bool sendSelect(uint8_t phraseIndex, uint16_t audioTrack) {
  if (selectBusy()) return false;
  Pending* p = allocate(CmdKind::Select);
  if (!p) return false;
  p->phraseIndex = phraseIndex;
  // Phrase IDs on the wire are 1-based to match the audio-file numbering docs.
  p->len = buildSel(p->buf, sizeof p->buf, g_bootId, p->seq, (uint8_t)(phraseIndex + 1), audioTrack);
  if (!p->len) { p->used = false; return false; }
  g_status.selectState = TxState::Sending;
  g_status.lastPhraseIndex = phraseIndex;
  return enqueue(p);
}

bool sendVolume(uint8_t volume) {
  Pending* p = allocate(CmdKind::Volume);
  if (!p) return false;
  p->len = buildVol(p->buf, sizeof p->buf, g_bootId, p->seq, volume);
  if (!p->len) { p->used = false; return false; }
  return enqueue(p);
}

bool sendPing() {
  Pending* p = allocate(CmdKind::Ping);
  if (!p) return false;
  p->len = buildPing(p->buf, sizeof p->buf, g_bootId, p->seq);
  if (!p->len) { p->used = false; return false; }
  return enqueue(p);
}

bool pollResult(TxResult& out) {
  if (!g_resCount) return false;
  out = g_results[g_resHead];
  g_resHead = (g_resHead + 1) % kResultQueue;
  g_resCount--;
  return true;
}

const Status& status() { return g_status; }

}  // namespace link
}  // namespace nc
