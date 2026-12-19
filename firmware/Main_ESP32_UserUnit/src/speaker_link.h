// Main-unit side of the NC1 UDP protocol (docs/06-wireless-protocol.md).
// Entirely non-blocking: update() is called from loop(); a missing or crashed
// speaker unit can never stall sensing, navigation or the dashboard.
#pragma once
#include <IPAddress.h>
#include <stdint.h>

#include "shared/nc_protocol.h"

namespace nc {
namespace link {

enum class TxState : uint8_t { Idle, Sending, Delivered, Failed };
const char* txStateName(TxState s);

enum class CmdKind : uint8_t { Select, Volume, Ping };

struct TxResult {
  CmdKind kind;
  uint32_t seq;
  bool delivered;      // an ACK arrived
  AckStatus ack;       // valid when delivered (Duplicate resolved to the original status)
  uint8_t phraseIndex; // Select only
  uint32_t rttMs;      // first transmission -> ACK
  uint8_t attempts;
  const char* failReason;  // when !delivered: "speaker offline" / "no ack"
};

struct Status {
  bool speakerKnown = false;
  bool speakerOnline = false;
  IPAddress speakerIp;
  uint32_t lastHbAgeMs = 0;
  uint32_t speakerBootId = 0, speakerUptimeS = 0;
  int32_t speakerRssi = 0;
  uint8_t audioState = 0, volume = 0;
  uint32_t speakerRestarts = 0;
  TxState selectState = TxState::Idle;
  bool lastSelectSpoken = false;
  AckStatus lastAck = AckStatus::Ok;
  uint8_t lastPhraseIndex = 0;
  uint32_t lastSeq = 0, lastRttMs = 0;
  uint32_t sent = 0, acked = 0, failed = 0, retries = 0, badPackets = 0, hbCount = 0;
  uint32_t rttMinMs = 0, rttMaxMs = 0, rttSumMs = 0;  // measured over delivered commands
};

void begin(uint32_t bootId);
void update(uint32_t nowMs);
// Returns false (and does nothing) if a selection is already in flight.
bool sendSelect(uint8_t phraseIndex, uint16_t audioTrack);
bool sendVolume(uint8_t volume);
bool sendPing();
bool selectBusy();
bool pollResult(TxResult& out);
const Status& status();

}  // namespace link
}  // namespace nc
