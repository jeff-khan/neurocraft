// NeuroCraft - Secondary ESP32 (Speaker Unit)
// Joins the Main unit's "Assistive_Comm" access point, receives NC1 phrase
// selections over UDP, rejects invalid and duplicate messages, plays audio via
// the selected backend, and acknowledges every command.
//
// Board:     ESP32 DevKit V1 (30-pin), Arduino core "esp32" by Espressif 3.3.x
// Audio:     NONE by default (no audio hardware yet) - see src/speaker_config.h
// Before building: copy src/secrets.example.h to src/secrets.h.

#include "src/speaker_app.h"

void setup() { spk::setup(); }

void loop() { spk::loop(); }
