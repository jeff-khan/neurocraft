// NeuroCraft Main <-> Speaker wireless protocol, version 1 ("NC1").
// Pure C++ so it can be unit-tested on the host. Full specification:
// docs/06-wireless-protocol.md.
//
// CANONICAL COPY: firmware/shared/. Run tools/sync_shared.py after editing.
//
// Wire format (one UDP datagram, ASCII, no trailing newline):
//   NC1|<TYPE>|<field>|<field>|...|<CRC>
// CRC = CRC-16/CCITT-FALSE over every byte before the final '|', written as
// four upper-case hex digits. Example:
//   NC1|SEL|1A2B3C4D|17|3|3|9F1E
#pragma once
// Include guard as well: the host tests see both the canonical file and a
// sketch copy; identical guards make them collapse into one definition.
#ifndef NC_SHARED_NC_PROTOCOL_H
#define NC_SHARED_NC_PROTOCOL_H
#include <stddef.h>
#include <stdint.h>

namespace nc {

constexpr uint16_t kUdpPort = 47800;      // both units listen on this port
constexpr size_t kMaxDatagram = 160;      // bytes, including CRC
constexpr size_t kMaxFields = 12;         // including "NC1" and TYPE
constexpr const char* kProtoTag = "NC1";

enum class MsgType : uint8_t { Unknown, Sel, Vol, Ping, Ack, Hb };

// ACK status codes sent by the speaker unit.
enum class AckStatus : uint8_t {
  Playing = 0,     // accepted, audio playback started
  Duplicate = 1,   // same (boot, seq) already handled; no replay
  NoAudio = 2,     // accepted, but no working audio backend
  BadPhrase = 3,   // phrase/track id out of range
  AudioError = 4,  // backend reported an error (missing file, no SD, ...)
  Ok = 5,          // non-playback command applied (VOL, PING)
  Invalid = 6,     // message parsed but fields invalid
};
const char* ackStatusName(AckStatus s);
// True when the ACK means the selection reached the speaker and the speaker
// believes it is (or was already) speaking it.
bool ackMeansSpoken(AckStatus s);

uint16_t crc16Ccitt(const uint8_t* data, size_t len);

// Parsed message view. Field pointers reference the caller's buffer, which
// parse() modifies in place (separators replaced with '\0').
struct Message {
  MsgType type = MsgType::Unknown;
  size_t fieldCount = 0;                // fields after TYPE, excluding CRC
  const char* fields[kMaxFields] = {};  // fields[0] is the first after TYPE
};

enum class ParseError : uint8_t {
  None, TooLong, BadTag, BadCrc, TooFewFields, TooManyFields, UnknownType, BadField
};
const char* parseErrorName(ParseError e);

// Parses buf[0..len) in place. buf must have room for one extra byte.
ParseError parse(char* buf, size_t len, Message& out);

// Helpers to read numeric fields strictly (whole field must be a number).
bool fieldU32(const char* s, uint32_t& out);
bool fieldHex32(const char* s, uint32_t& out);
bool fieldI32(const char* s, int32_t& out);

// ---------- Typed builders. Each returns bytes written (0 on overflow). ----------
// Main -> Speaker
size_t buildSel(char* out, size_t cap, uint32_t bootId, uint32_t seq,
                uint8_t phraseId, uint16_t audioTrack);
size_t buildVol(char* out, size_t cap, uint32_t bootId, uint32_t seq, uint8_t volume);
size_t buildPing(char* out, size_t cap, uint32_t bootId, uint32_t seq);
// Speaker -> Main
size_t buildAck(char* out, size_t cap, uint32_t bootId, uint32_t seq,
                AckStatus status, int32_t detail);
size_t buildHb(char* out, size_t cap, uint32_t speakerBootId, uint32_t hbSeq,
               uint32_t uptimeS, uint8_t audioState, uint8_t volume, int32_t rssi);

// ---------- Typed decoders (validate field count and ranges). ----------
struct SelMsg { uint32_t bootId, seq; uint8_t phraseId; uint16_t audioTrack; };
struct VolMsg { uint32_t bootId, seq; uint8_t volume; };
struct PingMsg { uint32_t bootId, seq; };
struct AckMsg { uint32_t bootId, seq; AckStatus status; int32_t detail; };
struct HbMsg { uint32_t speakerBootId, hbSeq, uptimeS; uint8_t audioState, volume; int32_t rssi; };

bool decodeSel(const Message& m, SelMsg& out);
bool decodeVol(const Message& m, VolMsg& out);
bool decodePing(const Message& m, PingMsg& out);
bool decodeAck(const Message& m, AckMsg& out);
bool decodeHb(const Message& m, HbMsg& out);

constexpr uint8_t kMaxVolume = 30;       // DFPlayer-style 0..30 scale
constexpr uint16_t kMaxAudioTrack = 255; // /mp3/0001.mp3 .. /mp3/0255.mp3

// Audio backend states reported in HB.
enum class AudioState : uint8_t { None = 0, Ready = 1, Playing = 2, Error = 3, NoMedia = 4 };
const char* audioStateName(uint8_t s);

// Duplicate filter for the speaker: remembers the last N sequence numbers of
// the current main-unit boot id. A new boot id clears the history.
class DuplicateFilter {
 public:
  static constexpr size_t kDepth = 16;
  // Returns true if (bootId, seq) was already seen; otherwise records it.
  bool seenBefore(uint32_t bootId, uint32_t seq);
  void clear();
  // Records the result of a handled seq so duplicates can be answered with it.
  void setResult(uint32_t seq, AckStatus st);
  bool resultFor(uint32_t seq, AckStatus& st) const;

 private:
  uint32_t bootId_ = 0;
  bool haveBoot_ = false;
  uint32_t seqs_[kDepth] = {};
  AckStatus results_[kDepth] = {};
  bool used_[kDepth] = {};
  size_t next_ = 0;
};

}  // namespace nc

#endif  // NC_SHARED_NC_PROTOCOL_H
