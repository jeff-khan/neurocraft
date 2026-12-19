// Structured configuration model for the Main ESP32 (User Unit).
// Pure C++ (host-testable). Persistence lives in config_store.cpp.
//
// Every default here is an EXPERIMENTAL STARTING POINT, not a validated value.
// Thresholds are in 12-bit ADC counts *relative to the tracked baseline* and
// must be calibrated per user, per sensor and per electrode placement using
// the dashboard's calibration tools. See docs/05-signal-processing.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "shared/nc_signal.h"

namespace nc {

constexpr uint8_t kMaxPhrases = 16;
constexpr size_t kPhraseLen = 40;   // characters (OLED shows up to 2 x 10 large or 3 x 21 small)
constexpr uint16_t kConfigSchema = 1;

struct NcConfig {
  EyeChannelParams eye;
  JawChannelParams jaw;
  uint8_t speakerVolume;                  // 0..30, sent to the speaker unit
  uint8_t phraseCount;                    // 1..kMaxPhrases
  char phrases[kMaxPhrases][kPhraseLen + 1];
  uint16_t audioTrack[kMaxPhrases];       // 1..255 -> /mp3/0001.mp3 etc. on the speaker
  bool jawEnabled;                        // allow disabling an unreliable channel
  bool eyeEnabled;
};

void configDefaults(NcConfig& c);
// Returns false and writes a human-readable reason when any field is invalid.
bool configValidate(const NcConfig& c, char* err, size_t errLen);
bool apPasswordValid(const char* pw);  // WPA2-PSK: 8..63 printable ASCII

// Firmware limits used by validation (documented in docs/08-dashboard-and-api.md).
namespace limits {
constexpr float kAdcMax = 4095.0f;
constexpr uint32_t kMinActiveMsMin = 20, kMinActiveMsMax = 5000;
constexpr uint32_t kMaxActiveMsMax = 20000;
constexpr uint32_t kReleaseMsMax = 1000;
constexpr uint32_t kCooldownMsMax = 10000;
constexpr float kSmoothTauMax = 500.0f;
constexpr float kBaselineTauMin = 200.0f, kBaselineTauMax = 60000.0f;
constexpr float kEnvelopeTauMin = 2.0f, kEnvelopeTauMax = 1000.0f;
}  // namespace limits

}  // namespace nc
