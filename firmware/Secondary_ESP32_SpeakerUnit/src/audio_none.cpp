// "No audio hardware" backend: the default until real audio hardware exists.
// It never pretends to speak: play() returns NoAudio and the state is None.
#include "speaker_config.h"
#if NC_AUDIO_BACKEND == NC_AUDIO_NONE
#include <Arduino.h>

#include "audio_backend.h"

namespace spk {
namespace {
class NoAudioBackend : public AudioBackend {
 public:
  const char* name() const override { return "none"; }
  bool begin() override {
    Serial.println("[audio] backend: NONE (no audio hardware configured) - selections will be ACKed as NO_AUDIO");
    return true;
  }
  void update(uint32_t) override {}
  nc::AckStatus play(uint16_t track) override {
    Serial.printf("[audio] would play track %u (/mp3/%04u.mp3) - no audio hardware\n", track, track);
    return nc::AckStatus::NoAudio;
  }
  nc::AckStatus setVolume(uint8_t v) override { vol_ = v; return nc::AckStatus::NoAudio; }
  nc::AudioState state() const override { return nc::AudioState::None; }
  uint8_t volume() const override { return vol_; }

 private:
  uint8_t vol_ = kDefaultVolume;
};
NoAudioBackend g_backend;
}  // namespace
AudioBackend& audioBackend() { return g_backend; }
}  // namespace spk
#endif
