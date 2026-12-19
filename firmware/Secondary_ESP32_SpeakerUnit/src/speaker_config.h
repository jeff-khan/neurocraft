// Secondary ESP32 (Speaker Unit) configuration.
// Board: ESP32 DevKit V1, 30-pin (ESP32-WROOM-32).
#pragma once
#include <stdint.h>

// ---------------------------------------------------------------------------
// AUDIO BACKEND SELECTION
//
// Status (2026-12-19): the owner has NOT yet acquired audio hardware, so the
// default is NC_AUDIO_NONE. With it the unit receives, validates and
// acknowledges selections, and answers NO_AUDIO, so the Main unit never shows a
// phrase as spoken.
//
// NC_AUDIO_DFPLAYER is the recommended option (see docs/07-audio-architecture.md).
// That code compiles but has NOT been tested on hardware. Select it only once
// a DFPlayer Mini, a microSD card with /mp3/0001.mp3 ... files and a speaker
// are wired as in docs/03-wiring.md. It also needs the "DFRobotDFPlayerMini"
// library.
// ---------------------------------------------------------------------------
#define NC_AUDIO_NONE 0
#define NC_AUDIO_DFPLAYER 1
#ifndef NC_AUDIO_BACKEND
#define NC_AUDIO_BACKEND NC_AUDIO_NONE
#endif

namespace spk {
namespace pins {
// Onboard LED. GPIO2 on most DOIT-style DevKit V1 boards (verify on yours;
// it is also a boot strapping pin, which is fine for an output LED).
constexpr uint8_t kStatusLed = 2;
// DFPlayer Mini UART (only used when NC_AUDIO_BACKEND == NC_AUDIO_DFPLAYER).
constexpr uint8_t kDfRx = 16;    // ESP32 RX2  <- DFPlayer TX
constexpr uint8_t kDfTx = 17;    // ESP32 TX2  -> 1 kOhm -> DFPlayer RX
constexpr uint8_t kDfBusy = 4;   // optional DFPlayer BUSY (low while playing per DFRobot wiki)
}  // namespace pins

namespace timing {
constexpr uint32_t kHeartbeatMs = 1000;
constexpr uint32_t kReconnectBaseMs = 2000;    // first reconnect wait
constexpr uint32_t kReconnectMaxMs = 30000;    // backoff cap
constexpr uint32_t kStatusPrintMs = 10000;
}  // namespace timing

constexpr uint8_t kDefaultVolume = 20;  // 0..30 (DFPlayer scale); Main unit sends its saved value
}  // namespace spk
