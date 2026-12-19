#include "nc_config.h"

#include <stdio.h>
#include <string.h>

namespace nc {

void configDefaults(NcConfig& c) {
  c = NcConfig{};
  // ---- Eye-blink channel (starting points; calibrate!) ----
  c.eye.smoothingTauMs = 15;
  c.eye.baselineTauMs = 5000;
  c.eye.adaptBaseline = true;
  c.eye.polarity = 1;  // vendor listings describe the output as HIGH when the eye is closed: verify
  c.eye.detector.threshold = 300;
  c.eye.detector.releaseThreshold = 150;
  c.eye.detector.minActiveMs = 600;   // intended to sit above typical natural-blink durations
  c.eye.detector.maxActiveMs = 3000;
  c.eye.detector.releaseMs = 60;
  c.eye.detector.cooldownMs = 800;
  // ---- Jaw channel / AD8232 (starting points; calibrate!) ----
  c.jaw.baselineTauMs = 1000;
  c.jaw.envelopeTauMs = 60;
  c.jaw.adaptBaseline = true;
  c.jaw.detector.threshold = 150;
  c.jaw.detector.releaseThreshold = 80;
  c.jaw.detector.minActiveMs = 300;
  c.jaw.detector.maxActiveMs = 3000;
  c.jaw.detector.releaseMs = 100;
  c.jaw.detector.cooldownMs = 1500;
  c.eyeEnabled = true;
  c.jawEnabled = true;
  c.speakerVolume = 20;
  static const char* kDefaults[] = {"I need water", "I am hungry", "I feel uncomfortable",
                                    "Yes",          "No",          "Thanks"};
  c.phraseCount = 6;
  for (uint8_t i = 0; i < c.phraseCount; i++) {
    strncpy(c.phrases[i], kDefaults[i], kPhraseLen);
    c.audioTrack[i] = (uint16_t)(i + 1);
  }
  for (uint8_t i = c.phraseCount; i < kMaxPhrases; i++) c.audioTrack[i] = (uint16_t)(i + 1);
}

static bool fail(char* err, size_t n, const char* msg) {
  if (err && n) snprintf(err, n, "%s", msg);
  return false;
}

static bool validDetector(const DetectorParams& d, const char* name, char* err, size_t n) {
  char buf[96];
  using namespace limits;
  if (!(d.threshold > 0 && d.threshold <= kAdcMax)) {
    snprintf(buf, sizeof buf, "%s threshold must be 1..4095", name);
    return fail(err, n, buf);
  }
  if (!(d.releaseThreshold >= 0 && d.releaseThreshold < d.threshold)) {
    snprintf(buf, sizeof buf, "%s release threshold must be >= 0 and below threshold", name);
    return fail(err, n, buf);
  }
  if (d.minActiveMs < kMinActiveMsMin || d.minActiveMs > kMinActiveMsMax) {
    snprintf(buf, sizeof buf, "%s min duration must be %lu..%lu ms", name, (unsigned long)kMinActiveMsMin,
             (unsigned long)kMinActiveMsMax);
    return fail(err, n, buf);
  }
  if (d.maxActiveMs != 0 && (d.maxActiveMs <= d.minActiveMs || d.maxActiveMs > kMaxActiveMsMax)) {
    snprintf(buf, sizeof buf, "%s max duration must be 0 (off) or > min and <= %lu ms", name,
             (unsigned long)kMaxActiveMsMax);
    return fail(err, n, buf);
  }
  if (d.releaseMs > kReleaseMsMax) {
    snprintf(buf, sizeof buf, "%s release time must be 0..%lu ms", name, (unsigned long)kReleaseMsMax);
    return fail(err, n, buf);
  }
  if (d.cooldownMs > kCooldownMsMax) {
    snprintf(buf, sizeof buf, "%s cooldown must be 0..%lu ms", name, (unsigned long)kCooldownMsMax);
    return fail(err, n, buf);
  }
  return true;
}

bool configValidate(const NcConfig& c, char* err, size_t n) {
  using namespace limits;
  if (!validDetector(c.eye.detector, "Eye", err, n)) return false;
  if (!validDetector(c.jaw.detector, "Jaw", err, n)) return false;
  if (c.eye.polarity != 1 && c.eye.polarity != -1) return fail(err, n, "Eye polarity must be +1 or -1");
  if (!(c.eye.smoothingTauMs >= 0 && c.eye.smoothingTauMs <= kSmoothTauMax))
    return fail(err, n, "Eye smoothing must be 0..500 ms");
  if (!(c.eye.baselineTauMs >= kBaselineTauMin && c.eye.baselineTauMs <= kBaselineTauMax))
    return fail(err, n, "Eye baseline time constant must be 200..60000 ms");
  if (!(c.jaw.baselineTauMs >= kBaselineTauMin && c.jaw.baselineTauMs <= kBaselineTauMax))
    return fail(err, n, "Jaw baseline time constant must be 200..60000 ms");
  if (!(c.jaw.envelopeTauMs >= kEnvelopeTauMin && c.jaw.envelopeTauMs <= kEnvelopeTauMax))
    return fail(err, n, "Jaw envelope time constant must be 2..1000 ms");
  if (c.speakerVolume > 30) return fail(err, n, "Speaker volume must be 0..30");
  if (c.phraseCount < 1 || c.phraseCount > kMaxPhrases) return fail(err, n, "Phrase count must be 1..16");
  for (uint8_t i = 0; i < c.phraseCount; i++) {
    size_t len = strnlen(c.phrases[i], kPhraseLen + 1);
    if (len == 0 || len > kPhraseLen) return fail(err, n, "Each phrase must be 1..40 characters");
    for (size_t k = 0; k < len; k++) {
      unsigned char ch = (unsigned char)c.phrases[i][k];
      if (ch < 0x20 || ch > 0x7E) return fail(err, n, "Phrases must use printable ASCII (OLED font limit)");
    }
    if (c.audioTrack[i] < 1 || c.audioTrack[i] > 255) return fail(err, n, "Audio track must be 1..255");
  }
  return true;
}

bool apPasswordValid(const char* pw) {
  if (!pw) return false;
  size_t len = strlen(pw);
  if (len < 8 || len > 63) return false;
  for (size_t i = 0; i < len; i++)
    if (pw[i] < 0x20 || pw[i] > 0x7E) return false;
  return true;
}

}  // namespace nc
