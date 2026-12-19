// Main ESP32 (User Unit) pin assignments and fixed constants.
// Board: ESP32 DevKit V1, 30-pin (ESP32-WROOM-32). See docs/03-wiring.md for
// the full wiring table, the electrical requirements of every connection and
// its verification status. Do NOT change a pin here without updating the docs.
#pragma once
#include <stdint.h>

namespace pins {
// I2C OLED (SSD1306, 128x64) - default ESP32 Arduino I2C pins.
constexpr uint8_t kOledSda = 21;
constexpr uint8_t kOledScl = 22;
// AD8232 module. GPIO34 is ADC1_CH6 (input-only, no internal pull resistors).
// ADC1 is required because ADC2 cannot be used while Wi-Fi is running.
constexpr uint8_t kJawAdc = 34;
constexpr uint8_t kJawLeadOffPlus = 32;   // AD8232 LO+ (logic output, 3.3 V supply)
constexpr uint8_t kJawLeadOffMinus = 33;  // AD8232 LO-
// Eye-blink sensor output. GPIO35 is ADC1_CH7 (input-only, no pull resistors).
// The sensor output MUST be <= 3.3 V at this pin: a 5 V-powered module needs
// the resistor divider described in docs/03-wiring.md.
constexpr uint8_t kEyeAdc = 35;
}  // namespace pins

namespace hw {
constexpr uint8_t kOledI2cAddress = 0x3C;  // common for 128x64 SSD1306; boot I2C scan confirms
constexpr uint32_t kI2cClockHz = 400000;
constexpr uint8_t kOledWidth = 128, kOledHeight = 64;
constexpr uint16_t kAdcMaxCount = 4095;           // 12-bit
constexpr uint16_t kAdcRailMargin = 16;           // counts from 0 / 4095 treated as "at the rail"
}  // namespace hw

namespace timing {
constexpr uint32_t kSamplePeriodMs = 2;       // 500 Hz per channel (see docs/05)
constexpr uint32_t kHistoryDecimation = 10;   // 50 Hz history for the dashboard graphs
constexpr uint32_t kSaturationMs = 200;       // rail time before "saturated" is reported
constexpr uint32_t kDisplayPeriodMs = 100;    // OLED refresh (I2C frame ~25 ms at 400 kHz)
constexpr uint32_t kSerialPlotPeriodMs = 20;  // 50 Hz serial plotter output
constexpr uint32_t kStatusHoldMs = 2500;      // how long transient OLED messages stay
}  // namespace timing

namespace net {
constexpr const char* kApSsid = "Assistive_Comm";
constexpr uint8_t kApChannel = 6;
constexpr uint8_t kApMaxClients = 4;          // speaker + phone + spare
// SoftAP default address. The speaker unit reaches the Main unit through its
// DHCP gateway address, so no static IPs are needed anywhere.
constexpr uint8_t kApIp[4] = {192, 168, 4, 1};
constexpr uint32_t kSpeakerHbTimeoutMs = 3500;  // speaker sends HB every 1000 ms
constexpr uint32_t kRetryIntervalMs = 250;
constexpr uint8_t kMaxAttempts = 4;             // 1 send + 3 retries, ~1 s worst case
}  // namespace net
