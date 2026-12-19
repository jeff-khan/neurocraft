// Audio output abstraction for the Speaker Unit. Exactly one backend is
// compiled in, selected by NC_AUDIO_BACKEND in speaker_config.h.
#pragma once
#include <stdint.h>

#include "shared/nc_protocol.h"

namespace spk {

class AudioBackend {
 public:
  virtual ~AudioBackend() = default;
  virtual const char* name() const = 0;
  virtual bool begin() = 0;                       // false: hardware not answering
  virtual void update(uint32_t nowMs) = 0;        // poll status, never blocks for long
  virtual nc::AckStatus play(uint16_t track) = 0; // track 1..255
  virtual nc::AckStatus setVolume(uint8_t v) = 0; // 0..30
  virtual nc::AudioState state() const = 0;
  virtual uint8_t volume() const = 0;
  virtual int32_t lastError() const { return 0; }  // backend-specific code, 0 = none
};

AudioBackend& audioBackend();

}  // namespace spk
