#include "config_store.h"

#include <Arduino.h>
#include <Preferences.h>

namespace nc {
namespace store {

static const char* kNs = "neurocraft";

// NVS keys are limited to 15 characters.
static void loadDetector(Preferences& p, const char* pre, DetectorParams& d) {
  char k[16];
  snprintf(k, sizeof k, "%sThr", pre);   d.threshold = p.getFloat(k, d.threshold);
  snprintf(k, sizeof k, "%sRel", pre);   d.releaseThreshold = p.getFloat(k, d.releaseThreshold);
  snprintf(k, sizeof k, "%sMin", pre);   d.minActiveMs = p.getUInt(k, d.minActiveMs);
  snprintf(k, sizeof k, "%sMax", pre);   d.maxActiveMs = p.getUInt(k, d.maxActiveMs);
  snprintf(k, sizeof k, "%sRelMs", pre); d.releaseMs = p.getUInt(k, d.releaseMs);
  snprintf(k, sizeof k, "%sCool", pre);  d.cooldownMs = p.getUInt(k, d.cooldownMs);
}

static void saveDetector(Preferences& p, const char* pre, const DetectorParams& d) {
  char k[16];
  snprintf(k, sizeof k, "%sThr", pre);   p.putFloat(k, d.threshold);
  snprintf(k, sizeof k, "%sRel", pre);   p.putFloat(k, d.releaseThreshold);
  snprintf(k, sizeof k, "%sMin", pre);   p.putUInt(k, d.minActiveMs);
  snprintf(k, sizeof k, "%sMax", pre);   p.putUInt(k, d.maxActiveMs);
  snprintf(k, sizeof k, "%sRelMs", pre); p.putUInt(k, d.releaseMs);
  snprintf(k, sizeof k, "%sCool", pre);  p.putUInt(k, d.cooldownMs);
}

void load(NcConfig& out, char* report, size_t reportLen) {
  configDefaults(out);
  NcConfig c = out;
  Preferences p;
  if (!p.begin(kNs, true)) {  // namespace does not exist yet (first boot)
    snprintf(report, reportLen, "No saved configuration; using defaults");
    return;
  }
  uint16_t schema = p.getUShort("schema", 0);
  loadDetector(p, "e", c.eye.detector);
  c.eye.smoothingTauMs = p.getFloat("eSmooth", c.eye.smoothingTauMs);
  c.eye.baselineTauMs = p.getFloat("eBase", c.eye.baselineTauMs);
  c.eye.adaptBaseline = p.getBool("eAdapt", c.eye.adaptBaseline);
  c.eye.polarity = p.getChar("ePol", c.eye.polarity);
  c.eyeEnabled = p.getBool("eEn", c.eyeEnabled);
  loadDetector(p, "j", c.jaw.detector);
  c.jaw.baselineTauMs = p.getFloat("jBase", c.jaw.baselineTauMs);
  c.jaw.envelopeTauMs = p.getFloat("jEnv", c.jaw.envelopeTauMs);
  c.jaw.adaptBaseline = p.getBool("jAdapt", c.jaw.adaptBaseline);
  c.jawEnabled = p.getBool("jEn", c.jawEnabled);
  c.speakerVolume = p.getUChar("vol", c.speakerVolume);
  if (p.isKey("pCount")) {
    c.phraseCount = p.getUChar("pCount", c.phraseCount);
    for (uint8_t i = 0; i < kMaxPhrases; i++) {
      char k[8];
      snprintf(k, sizeof k, "p%u", i);
      if (p.isKey(k)) p.getString(k, c.phrases[i], sizeof c.phrases[i]);
      snprintf(k, sizeof k, "t%u", i);
      c.audioTrack[i] = p.getUShort(k, c.audioTrack[i]);
    }
  }
  p.end();

  char err[96];
  if (!configValidate(c, err, sizeof err)) {
    snprintf(report, reportLen, "Saved configuration rejected (%s); defaults loaded, saved data kept until next save", err);
    return;  // out still holds defaults
  }
  out = c;
  snprintf(report, reportLen, schema ? "Saved configuration loaded (schema %u)" : "Defaults (nothing saved yet)",
           (unsigned)schema);
}

bool save(const NcConfig& c) {
  char err[96];
  if (!configValidate(c, err, sizeof err)) return false;
  Preferences p;
  if (!p.begin(kNs, false)) return false;
  p.putUShort("schema", kConfigSchema);
  saveDetector(p, "e", c.eye.detector);
  p.putFloat("eSmooth", c.eye.smoothingTauMs);
  p.putFloat("eBase", c.eye.baselineTauMs);
  p.putBool("eAdapt", c.eye.adaptBaseline);
  p.putChar("ePol", c.eye.polarity);
  p.putBool("eEn", c.eyeEnabled);
  saveDetector(p, "j", c.jaw.detector);
  p.putFloat("jBase", c.jaw.baselineTauMs);
  p.putFloat("jEnv", c.jaw.envelopeTauMs);
  p.putBool("jAdapt", c.jaw.adaptBaseline);
  p.putBool("jEn", c.jawEnabled);
  p.putUChar("vol", c.speakerVolume);
  p.putUChar("pCount", c.phraseCount);
  for (uint8_t i = 0; i < kMaxPhrases; i++) {
    char k[8];
    snprintf(k, sizeof k, "p%u", i);
    if (i < c.phraseCount) p.putString(k, c.phrases[i]);
    else if (p.isKey(k)) p.remove(k);
    snprintf(k, sizeof k, "t%u", i);
    p.putUShort(k, c.audioTrack[i]);
  }
  p.end();
  return true;
}

bool clearSaved() {
  Preferences p;
  if (!p.begin(kNs, false)) return false;
  // Keep the Wi-Fi password: clearing calibration must not lock out the phone or speaker.
  char pw[65] = {0};
  bool hadPw = p.isKey("apPw") && p.getString("apPw", pw, sizeof pw) > 0;
  bool ok = p.clear();
  if (hadPw) p.putString("apPw", pw);
  p.end();
  return ok;
}

bool loadApPassword(char* out, size_t len) {
  Preferences p;
  if (!p.begin(kNs, true)) return false;
  bool ok = p.isKey("apPw") && p.getString("apPw", out, len) > 0;
  p.end();
  return ok && apPasswordValid(out);
}

bool saveApPassword(const char* pw) {
  if (!apPasswordValid(pw)) return false;
  Preferences p;
  if (!p.begin(kNs, false)) return false;
  bool ok = p.putString("apPw", pw) > 0;
  p.end();
  return ok;
}

}  // namespace store
}  // namespace nc
