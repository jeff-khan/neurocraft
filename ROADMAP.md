# Roadmap

Status markers: ✅ done · 🔶 in progress · ⬜ not started. "Done" for hardware
items means measured and logged in `hardware/verification-log.md`.

## Phase 1 – Project audit
- ✅ Audit of available information (no photos or datasheets supplied; unknowns listed)
- ⬜ Photos/datasheets of the eye sensor, AD8232 board, OLED (owner)

## Phase 2 – Engineering design
- ✅ Architecture, wiring tables, network, signal-processing, software, audio design docs

## Phase 3 – Hardware implementation
- ⬜ Stage 1 verification: eye-sensor output level, AD8232 supply/LO, OLED address, current draw
- ⬜ Resolve all PENDING rows in docs/03-wiring.md

## Phase 4 – Main ESP32 firmware
- ✅ Implemented and compiling (sensors, detection, OLED, AP, web API, NVS)
- ⬜ First flash and Stage 2–4 tests on hardware

## Phase 5 – Secondary ESP32 firmware
- ✅ Receiver, validation, dedup, ACK, heartbeat, reconnection, no-audio backend
- 🔶 DFPlayer backend written (disabled, untested). Waiting for hardware purchase
- ⬜ Stage 5 tests

## Phase 6 – Mobile dashboard
- ✅ Implemented and embedded. Checked with a simulated API
- ⬜ Stage 7 tests on a phone

## Phase 7 – Integration
- ⬜ Stage 6 Wi-Fi tests, Stage 8 full integration, measured latency/reliability
- ⬜ AD8232 suitability decision (keep, re-tune, or propose a dedicated EMG sensor)

## Phase 8 – Documentation
- ✅ Engineering docs, test procedures, troubleshooting, presentation outline
- ⬜ Fill in measured results and finalise slide 6

## Later / ideas
- SH1106 OLED support if the display turns out to be SH1106
- Phrase categories / scanning keyboard
- Battery voltage monitoring
- Enclosure and strain relief for electrode leads
