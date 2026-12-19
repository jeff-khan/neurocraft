// NeuroCraft - Main ESP32 (User Unit)
// Biological signal acquisition (eye-blink sensor + AD8232), intentional-event
// detection, OLED phrase navigation, Wi-Fi SoftAP, mobile dashboard, NVS
// configuration, and the NC1 link to the Secondary (Speaker) ESP32.
//
// Board:   ESP32 DevKit V1 (30-pin), Arduino core "esp32" by Espressif 3.3.x
// Libraries: Adafruit SSD1306, Adafruit GFX Library, Adafruit BusIO
// Before building: copy src/secrets.example.h to src/secrets.h.
// Docs:    ../../docs/ (wiring, safety, calibration, testing)
//
// SAFETY: never connect electrodes to a person while this board is powered
// from, or connected by USB to, a mains-connected computer or charger.
// Read docs/04-electrical-safety.md before any human testing.

#include "src/app.h"

void setup() { nc::app::setup(); }

void loop() { nc::app::loop(); }
