// 128x64 SSD1306 OLED user interface (Main ESP32).
#pragma once
#include <stdint.h>

namespace nc {
namespace display {

struct Model {
  uint8_t apClients = 0;
  bool speakerOnline = false;
  bool speakerAudio = false;   // speaker reports a working audio backend
  bool eyeOk = true;           // false: saturated / disabled
  bool jawOk = true;           // false: lead-off / saturated / disabled
  bool jawLeadOff = false;
  bool calibrating = false;
  const char* phrase = "";
  uint8_t index = 0, count = 0;
  float eyeLevel = 0;          // activation / threshold (1.0 = at threshold)
  float jawLevel = 0;
  uint8_t eyeState = 0, jawState = 0;  // nc::DetState values
  const char* message = "";    // status line (SYSTEM READY, SENDING, ...)
};

// Returns false if no display answered at the configured address. The rest of
// the system keeps working without a display.
bool begin();
bool present();
void render(const Model& m);
void splash(const char* line1, const char* line2);

}  // namespace display
}  // namespace nc
