// See nc_protocol.h. CANONICAL COPY lives in firmware/shared/.
#include "nc_protocol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace nc {

const char* ackStatusName(AckStatus s) {
  switch (s) {
    case AckStatus::Playing: return "PLAYING";
    case AckStatus::Duplicate: return "DUPLICATE";
    case AckStatus::NoAudio: return "NO_AUDIO";
    case AckStatus::BadPhrase: return "BAD_PHRASE";
    case AckStatus::AudioError: return "AUDIO_ERROR";
    case AckStatus::Ok: return "OK";
    case AckStatus::Invalid: return "INVALID";
  }
  return "?";
}

bool ackMeansSpoken(AckStatus s) { return s == AckStatus::Playing; }

const char* parseErrorName(ParseError e) {
  switch (e) {
    case ParseError::None: return "none";
    case ParseError::TooLong: return "too_long";
    case ParseError::BadTag: return "bad_tag";
    case ParseError::BadCrc: return "bad_crc";
    case ParseError::TooFewFields: return "too_few_fields";
    case ParseError::TooManyFields: return "too_many_fields";
    case ParseError::UnknownType: return "unknown_type";
    case ParseError::BadField: return "bad_field";
  }
  return "?";
}

const char* audioStateName(uint8_t s) {
  switch ((AudioState)s) {
    case AudioState::None: return "NONE";
    case AudioState::Ready: return "READY";
    case AudioState::Playing: return "PLAYING";
    case AudioState::Error: return "ERROR";
    case AudioState::NoMedia: return "NO_MEDIA";
  }
  return "?";
}

uint16_t crc16Ccitt(const uint8_t* data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= (uint16_t)data[i] << 8;
    for (int b = 0; b < 8; b++) crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
  }
  return crc;
}

static MsgType typeFromString(const char* s) {
  if (!strcmp(s, "SEL")) return MsgType::Sel;
  if (!strcmp(s, "VOL")) return MsgType::Vol;
  if (!strcmp(s, "PING")) return MsgType::Ping;
  if (!strcmp(s, "ACK")) return MsgType::Ack;
  if (!strcmp(s, "HB")) return MsgType::Hb;
  return MsgType::Unknown;
}

static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

ParseError parse(char* buf, size_t len, Message& out) {
  out = Message();
  if (len == 0 || len >= kMaxDatagram) return ParseError::TooLong;
  buf[len] = '\0';
  if (strlen(buf) != len) return ParseError::BadField;  // embedded NUL
  // Locate the CRC separator (last '|').
  char* lastBar = strrchr(buf, '|');
  if (!lastBar || (size_t)(buf + len - (lastBar + 1)) != 4) return ParseError::BadCrc;
  uint16_t rx = 0;
  for (int i = 1; i <= 4; i++) {
    int v = hexVal(lastBar[i]);
    if (v < 0) return ParseError::BadCrc;
    rx = (uint16_t)((rx << 4) | v);
  }
  if (crc16Ccitt((const uint8_t*)buf, (size_t)(lastBar - buf)) != rx) return ParseError::BadCrc;
  *lastBar = '\0';

  const char* parts[kMaxFields + 1];
  size_t n = 0;
  char* p = buf;
  parts[n++] = p;
  for (; *p; p++) {
    if (*p == '|') {
      *p = '\0';
      if (n >= kMaxFields) return ParseError::TooManyFields;
      parts[n++] = p + 1;
    }
  }
  if (strcmp(parts[0], kProtoTag) != 0) return ParseError::BadTag;
  if (n < 2) return ParseError::TooFewFields;
  out.type = typeFromString(parts[1]);
  if (out.type == MsgType::Unknown) return ParseError::UnknownType;
  out.fieldCount = n - 2;
  for (size_t i = 0; i < out.fieldCount; i++) out.fields[i] = parts[i + 2];
  return ParseError::None;
}

bool fieldU32(const char* s, uint32_t& out) {
  if (!s || !*s || strlen(s) > 10) return false;
  uint64_t v = 0;
  for (const char* c = s; *c; c++) {
    if (*c < '0' || *c > '9') return false;
    v = v * 10 + (uint64_t)(*c - '0');
  }
  if (v > 0xFFFFFFFFull) return false;
  out = (uint32_t)v;
  return true;
}

bool fieldI32(const char* s, int32_t& out) {
  if (!s || !*s) return false;
  bool neg = (*s == '-');
  uint32_t u;
  if (!fieldU32(neg ? s + 1 : s, u)) return false;
  if (neg ? u > 2147483648u : u > 2147483647u) return false;
  out = neg ? (int32_t)(0u - u) : (int32_t)u;
  return true;
}

bool fieldHex32(const char* s, uint32_t& out) {
  if (!s || strlen(s) != 8) return false;
  uint32_t v = 0;
  for (const char* c = s; *c; c++) {
    int h = hexVal(*c);
    if (h < 0) return false;
    v = (v << 4) | (uint32_t)h;
  }
  out = v;
  return true;
}

// Appends "|CRC" to a body already written into out (length bodyLen).
static size_t finish(char* out, size_t cap, int bodyLen) {
  if (bodyLen <= 0 || (size_t)bodyLen + 5 >= cap || (size_t)bodyLen + 5 >= kMaxDatagram) return 0;
  uint16_t crc = crc16Ccitt((const uint8_t*)out, (size_t)bodyLen);
  int n = snprintf(out + bodyLen, cap - (size_t)bodyLen, "|%04X", crc);
  if (n != 5) return 0;
  return (size_t)bodyLen + 5;
}

size_t buildSel(char* out, size_t cap, uint32_t bootId, uint32_t seq, uint8_t phraseId, uint16_t audioTrack) {
  int n = snprintf(out, cap, "NC1|SEL|%08lX|%lu|%u|%u", (unsigned long)bootId, (unsigned long)seq,
                   (unsigned)phraseId, (unsigned)audioTrack);
  return finish(out, cap, n);
}
size_t buildVol(char* out, size_t cap, uint32_t bootId, uint32_t seq, uint8_t volume) {
  int n = snprintf(out, cap, "NC1|VOL|%08lX|%lu|%u", (unsigned long)bootId, (unsigned long)seq, (unsigned)volume);
  return finish(out, cap, n);
}
size_t buildPing(char* out, size_t cap, uint32_t bootId, uint32_t seq) {
  int n = snprintf(out, cap, "NC1|PING|%08lX|%lu", (unsigned long)bootId, (unsigned long)seq);
  return finish(out, cap, n);
}
size_t buildAck(char* out, size_t cap, uint32_t bootId, uint32_t seq, AckStatus status, int32_t detail) {
  int n = snprintf(out, cap, "NC1|ACK|%08lX|%lu|%u|%ld", (unsigned long)bootId, (unsigned long)seq,
                   (unsigned)status, (long)detail);
  return finish(out, cap, n);
}
size_t buildHb(char* out, size_t cap, uint32_t speakerBootId, uint32_t hbSeq, uint32_t uptimeS,
               uint8_t audioState, uint8_t volume, int32_t rssi) {
  int n = snprintf(out, cap, "NC1|HB|%08lX|%lu|%lu|%u|%u|%ld", (unsigned long)speakerBootId,
                   (unsigned long)hbSeq, (unsigned long)uptimeS, (unsigned)audioState, (unsigned)volume,
                   (long)rssi);
  return finish(out, cap, n);
}

bool decodeSel(const Message& m, SelMsg& o) {
  uint32_t pid, trk;
  if (m.type != MsgType::Sel || m.fieldCount != 4) return false;
  if (!fieldHex32(m.fields[0], o.bootId) || !fieldU32(m.fields[1], o.seq) ||
      !fieldU32(m.fields[2], pid) || !fieldU32(m.fields[3], trk))
    return false;
  if (pid > 255 || trk < 1 || trk > kMaxAudioTrack) return false;
  o.phraseId = (uint8_t)pid;
  o.audioTrack = (uint16_t)trk;
  return true;
}
bool decodeVol(const Message& m, VolMsg& o) {
  uint32_t v;
  if (m.type != MsgType::Vol || m.fieldCount != 3) return false;
  if (!fieldHex32(m.fields[0], o.bootId) || !fieldU32(m.fields[1], o.seq) || !fieldU32(m.fields[2], v)) return false;
  if (v > kMaxVolume) return false;
  o.volume = (uint8_t)v;
  return true;
}
bool decodePing(const Message& m, PingMsg& o) {
  if (m.type != MsgType::Ping || m.fieldCount != 2) return false;
  return fieldHex32(m.fields[0], o.bootId) && fieldU32(m.fields[1], o.seq);
}
bool decodeAck(const Message& m, AckMsg& o) {
  uint32_t st;
  if (m.type != MsgType::Ack || m.fieldCount != 4) return false;
  if (!fieldHex32(m.fields[0], o.bootId) || !fieldU32(m.fields[1], o.seq) || !fieldU32(m.fields[2], st) ||
      !fieldI32(m.fields[3], o.detail))
    return false;
  if (st > (uint32_t)AckStatus::Invalid) return false;
  o.status = (AckStatus)st;
  return true;
}
bool decodeHb(const Message& m, HbMsg& o) {
  uint32_t as, vol;
  if (m.type != MsgType::Hb || m.fieldCount != 6) return false;
  if (!fieldHex32(m.fields[0], o.speakerBootId) || !fieldU32(m.fields[1], o.hbSeq) ||
      !fieldU32(m.fields[2], o.uptimeS) || !fieldU32(m.fields[3], as) || !fieldU32(m.fields[4], vol) ||
      !fieldI32(m.fields[5], o.rssi))
    return false;
  if (as > (uint32_t)AudioState::NoMedia || vol > kMaxVolume) return false;
  o.audioState = (uint8_t)as;
  o.volume = (uint8_t)vol;
  return true;
}

void DuplicateFilter::clear() {
  haveBoot_ = false;
  for (size_t i = 0; i < kDepth; i++) used_[i] = false;
  next_ = 0;
}

bool DuplicateFilter::seenBefore(uint32_t bootId, uint32_t seq) {
  if (!haveBoot_ || bootId != bootId_) {
    clear();
    haveBoot_ = true;
    bootId_ = bootId;
  }
  for (size_t i = 0; i < kDepth; i++)
    if (used_[i] && seqs_[i] == seq) return true;
  seqs_[next_] = seq;
  results_[next_] = AckStatus::Ok;
  used_[next_] = true;
  next_ = (next_ + 1) % kDepth;
  return false;
}

void DuplicateFilter::setResult(uint32_t seq, AckStatus st) {
  for (size_t i = 0; i < kDepth; i++)
    if (used_[i] && seqs_[i] == seq) { results_[i] = st; return; }
}

bool DuplicateFilter::resultFor(uint32_t seq, AckStatus& st) const {
  for (size_t i = 0; i < kDepth; i++)
    if (used_[i] && seqs_[i] == seq) { st = results_[i]; return true; }
  return false;
}

}  // namespace nc
