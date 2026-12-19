#include "display.h"

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include <string.h>

#include "board_config.h"
#include "shared/nc_signal.h"

namespace nc {
namespace display {

namespace {
Adafruit_SSD1306 g_oled(hw::kOledWidth, hw::kOledHeight, &Wire, -1);
bool g_present = false;

// Draws a small horizontal level bar; the tick marks the threshold (level 1.0).
void bar(int16_t x, int16_t y, int16_t w, float level, bool active) {
  g_oled.drawRect(x, y, w, 6, SSD1306_WHITE);
  float f = level / 1.5f;  // bar full scale = 1.5 x threshold
  if (f < 0) f = 0;
  if (f > 1) f = 1;
  int16_t fill = (int16_t)((w - 2) * f);
  if (fill > 0) g_oled.fillRect(x + 1, y + 1, fill, 4, SSD1306_WHITE);
  int16_t tick = x + 1 + (int16_t)((w - 2) / 1.5f);
  g_oled.drawFastVLine(tick, y - 1, 8, active ? SSD1306_WHITE : SSD1306_INVERSE);
}

// Word-wraps text into at most maxLines lines of maxChars; returns line count.
int wrap(const char* text, int maxChars, char lines[][24], int maxLines) {
  int n = 0;
  const char* p = text;
  while (*p && n < maxLines) {
    while (*p == ' ') p++;
    int len = (int)strlen(p);
    int take = len <= maxChars ? len : maxChars;
    if (len > maxChars) {
      int cut = take;
      while (cut > 0 && p[cut] != ' ') cut--;
      if (cut > 0) take = cut;
    }
    memcpy(lines[n], p, take);
    lines[n][take] = '\0';
    n++;
    p += take;
  }
  return n;
}
}  // namespace

bool begin() {
  Wire.begin(pins::kOledSda, pins::kOledScl);
  Wire.setClock(hw::kI2cClockHz);
  Wire.beginTransmission(hw::kOledI2cAddress);
  if (Wire.endTransmission() != 0) return g_present = false;  // nothing at this address
  g_present = g_oled.begin(SSD1306_SWITCHCAPVCC, hw::kOledI2cAddress);
  if (g_present) {
    g_oled.clearDisplay();
    g_oled.setTextColor(SSD1306_WHITE);
    g_oled.cp437(true);
    g_oled.display();
  }
  return g_present;
}

bool present() { return g_present; }

void splash(const char* line1, const char* line2) {
  if (!g_present) return;
  g_oled.clearDisplay();
  g_oled.setTextSize(2);
  g_oled.setCursor(4, 12);
  g_oled.print(line1);
  g_oled.setTextSize(1);
  g_oled.setCursor(4, 40);
  g_oled.print(line2);
  g_oled.display();
}

void render(const Model& m) {
  if (!g_present) return;
  g_oled.clearDisplay();
  g_oled.setTextSize(1);

  // ---- Top status bar (y 0..8) ----
  g_oled.setCursor(0, 0);
  g_oled.printf("AP%u", m.apClients);
  g_oled.setCursor(24, 0);
  g_oled.print(m.speakerOnline ? (m.speakerAudio ? "SPK" : "SPK?") : "SPK-");
  g_oled.setCursor(60, 0);
  g_oled.print(m.eyeOk ? "E" : "E!");
  g_oled.setCursor(76, 0);
  g_oled.print(m.jawLeadOff ? "J:LO" : (m.jawOk ? "J" : "J!"));
  if (m.calibrating) {
    g_oled.setCursor(104, 0);
    g_oled.print("CAL");
  }
  g_oled.drawFastHLine(0, 9, hw::kOledWidth, SSD1306_WHITE);

  // ---- Phrase area (y 11..44) ----
  char lines[3][24];
  int n = wrap(m.phrase, 10, lines, 3);
  if (n <= 2 && strlen(m.phrase) <= 20) {  // large font fits
    g_oled.setTextSize(2);
    int16_t y = (n == 1) ? 20 : 12;
    for (int i = 0; i < n; i++) {
      g_oled.setCursor(0, y + i * 17);
      g_oled.print(lines[i]);
    }
  } else {
    n = wrap(m.phrase, 21, lines, 3);
    g_oled.setTextSize(1);
    for (int i = 0; i < n; i++) {
      g_oled.setCursor(0, 13 + i * 10);
      g_oled.print(lines[i]);
    }
  }

  // ---- Position + activity bars (y 46..53) ----
  g_oled.setTextSize(1);
  g_oled.setCursor(0, 46);
  g_oled.printf("%u/%u", (unsigned)(m.index + 1), (unsigned)m.count);
  g_oled.setCursor(34, 46);
  g_oled.print("E");
  bar(42, 47, 34, m.eyeLevel, m.eyeState != (uint8_t)DetState::Idle);
  g_oled.setCursor(82, 46);
  g_oled.print("J");
  bar(90, 47, 38, m.jawLevel, m.jawState != (uint8_t)DetState::Idle);

  // ---- Status line (y 56..63), inverted for visibility ----
  g_oled.fillRect(0, 55, hw::kOledWidth, 9, SSD1306_WHITE);
  g_oled.setTextColor(SSD1306_BLACK);
  int16_t w = (int16_t)strlen(m.message) * 6;
  g_oled.setCursor(w < hw::kOledWidth ? (hw::kOledWidth - w) / 2 : 0, 56);
  g_oled.print(m.message);
  g_oled.setTextColor(SSD1306_WHITE);

  g_oled.display();
}

}  // namespace display
}  // namespace nc
