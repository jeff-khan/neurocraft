# Changelog

All notable changes. Format based on Keep a Changelog. Versions follow SemVer.

## [0.1.0] - 2026-12-19
### Added
- Repository structure, README, roadmap, engineering docs 01–11, safety rules,
  software test report, presentation outline, hardware verification log (all PENDING).
- Shared C++ library: EMA, running statistics, intentional-event state machine
  (IDLE/CANDIDATE/ACTIVE/RELEASE/COOLDOWN), eye and jaw channel pipelines,
  NC1 protocol (CRC-16, strict parsing, typed builders/decoders), duplicate filter.
- Host unit tests (66 checks, ASan/UBSan).
- Main ESP32 firmware: 500 Hz sensor task, lead-off and saturation monitoring,
  calibration recorder, circular phrase navigation, SSD1306 UI, SoftAP, HTTP API,
  NVS configuration with validation and per-key upgrades, non-blocking NC1 link
  with retries/heartbeat monitoring/RTT measurement, serial diagnostics and plotter output.
- Mobile dashboard (embedded, gzipped): live graphs, calibration assistant,
  settings, phrases, speaker controls, diagnostics.
- Secondary ESP32 firmware: Wi-Fi station with backoff, NC1 receiver, sender
  check, dedup, ACK, heartbeat, audio backend interface, no-audio backend
  (default), DFPlayer backend (disabled, untested).
- Tools: dashboard embedder, shared-code sync, simulated-data mock server.
- CI: host tests, sync/dashboard checks, ESP32 compile of both sketches.
### Not yet done
- Any test on real hardware. Audio hardware not acquired.
