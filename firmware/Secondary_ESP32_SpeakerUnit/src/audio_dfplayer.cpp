// DFPlayer Mini backend - CANDIDATE, NOT HARDWARE-TESTED.
// Compiled only when NC_AUDIO_BACKEND == NC_AUDIO_DFPLAYER (speaker_config.h).
// Library: DFRobotDFPlayerMini (DFRobot), install via Library Manager.
//
// File convention: microSD card folder /mp3/ containing 0001.mp3 ... 0255.mp3.
// playMp3Folder(n) addresses files by that number, which avoids the DFPlayer's
// "FAT copy order" indexing pitfall of play(n).
#include "speaker_config.h"
#if NC_AUDIO_BACKEND == NC_AUDIO_DFPLAYER
#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>
#include <HardwareSerial.h>

#include "audio_backend.h"

namespace spk {
namespace {
class DfPlayerBackend : public AudioBackend {
 public:
  const char* name() const override { return "dfplayer"; }

  bool begin() override {
    serial_.begin(9600, SERIAL_8N1, pins::kDfRx, pins::kDfTx);
    pinMode(pins::kDfBusy, INPUT_PULLUP);
    dfp_.setTimeOut(500);
    // begin() resets the module and waits up to ~2 s for it to report the card.
    online_ = dfp_.begin(serial_, /*isACK=*/true, /*doReset=*/true);
    if (!online_) {
      Serial.println("[audio] DFPlayer did not respond or no card: check wiring, power, microSD");
      state_ = nc::AudioState::NoMedia;
      return false;
    }
    dfp_.volume(vol_);
    state_ = nc::AudioState::Ready;
    Serial.println("[audio] DFPlayer online");
    return true;
  }

  void update(uint32_t) override {
    if (dfp_.available()) {
      uint8_t type = dfp_.readType();
      int value = dfp_.read();
      switch (type) {
        case DFPlayerPlayFinished: state_ = nc::AudioState::Ready; break;
        case DFPlayerCardRemoved: state_ = nc::AudioState::NoMedia; online_ = false; break;
        case DFPlayerCardOnline:
        case DFPlayerCardInserted: state_ = nc::AudioState::Ready; online_ = true; break;
        case DFPlayerError:
          lastError_ = value;  // e.g. FileMismatch (6), FileIndexOut (5)
          state_ = nc::AudioState::Error;
          Serial.printf("[audio] DFPlayer error %d\n", value);
          break;
        default: break;
      }
    }
    // BUSY is optional; if wired it gives a direct "playing" indication.
    if (state_ == nc::AudioState::Playing && digitalRead(pins::kDfBusy) == HIGH &&
        millis() - playStartMs_ > 500) {
      state_ = nc::AudioState::Ready;
    }
  }

  nc::AckStatus play(uint16_t track) override {
    if (!online_) return nc::AckStatus::AudioError;
    dfp_.playMp3Folder(track);
    playStartMs_ = millis();
    state_ = nc::AudioState::Playing;
    // NOTE: the DFPlayer reports a missing file asynchronously (DFPlayerError),
    // so PLAYING here means "play command accepted", not "audio confirmed".
    return nc::AckStatus::Playing;
  }

  nc::AckStatus setVolume(uint8_t v) override {
    if (v > nc::kMaxVolume) return nc::AckStatus::Invalid;
    vol_ = v;
    if (!online_) return nc::AckStatus::AudioError;
    dfp_.volume(v);
    return nc::AckStatus::Ok;
  }

  nc::AudioState state() const override { return state_; }
  uint8_t volume() const override { return vol_; }
  int32_t lastError() const override { return lastError_; }

 private:
  HardwareSerial serial_{2};
  DFRobotDFPlayerMini dfp_;
  bool online_ = false;
  nc::AudioState state_ = nc::AudioState::None;
  uint8_t vol_ = kDefaultVolume;
  int32_t lastError_ = 0;
  uint32_t playStartMs_ = 0;
};
DfPlayerBackend g_backend;
}  // namespace
AudioBackend& audioBackend() { return g_backend; }
}  // namespace spk
#endif
