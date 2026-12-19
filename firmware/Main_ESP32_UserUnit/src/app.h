// Main-unit application core: owns the runtime configuration, phrase
// navigation, event handling and status messages. All functions here are
// called from the Arduino loop() task only (the web server runs there too).
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "nc_config.h"
#include "sensors.h"

namespace nc {
namespace app {

void setup();
void loop();

const NcConfig& config();
// Validates, applies to the running system, and optionally saves to NVS.
bool applyConfig(const NcConfig& candidate, bool persist, char* err, size_t errLen);
bool saveConfig();
void restoreDefaults(bool persist);
void reloadSaved();
const char* configReport();
bool configDirty();  // applied but not yet saved

uint8_t phraseIndex();
const char* statusText();
void setStatus(const char* msg, uint32_t holdMs);

bool setApPassword(const char* pw, char* err, size_t errLen);
void scheduleReboot(uint32_t delayMs);
uint32_t bootId();

// Last few events, for the dashboard event log.
struct LoggedEvent { uint32_t ms; char text[40]; };
size_t recentEvents(LoggedEvent* out, size_t max);

bool playPhraseManually(uint8_t index);  // dashboard "play" button
bool setVolume(uint8_t vol, bool persist);

}  // namespace app
}  // namespace nc
