// Persistent configuration in ESP32 NVS (Arduino Preferences library).
#pragma once
#include <stddef.h>

#include "nc_config.h"

namespace nc {
namespace store {

// Loads saved values on top of defaults. Missing keys keep their defaults, so
// adding new settings in a firmware update does not wipe older ones. If the
// merged result fails validation, defaults are used and `report` explains why;
// the saved data is left untouched until the next explicit save.
void load(NcConfig& out, char* report, size_t reportLen);
bool save(const NcConfig& c);
bool clearSaved();  // erases all saved calibration (restore defaults + save)
bool loadApPassword(char* out, size_t len);  // false if none saved
bool saveApPassword(const char* pw);

}  // namespace store
}  // namespace nc
