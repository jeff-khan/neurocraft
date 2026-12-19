# NeuroCraft

**A dual-ESP32, wireless, hands-free phrase communicator.** An intentional eye
closure moves to the **next** phrase. A jaw clench **selects** it. The phrase is
sent over Wi-Fi to a second ESP32 that speaks it. A caregiver's phone configures
and calibrates the system through a local web dashboard. No router or internet
is needed.

> ⚠️ Research prototype, **not a medical device**. Read
> [docs/04-electrical-safety.md](docs/04-electrical-safety.md) before connecting
> electrodes to anyone. Battery power only while electrodes are attached.

## Project status (2026-12-19, v0.1.0)

| Area | State |
|---|---|
| Main ESP32 firmware | Implemented. **Compiles** (esp32 core 3.3.13, 0 warnings). **Not yet run on hardware** |
| Speaker ESP32 firmware | Implemented with a **no-audio** backend (no audio hardware yet). DFPlayer backend written, compiles, disabled, untested |
| Mobile dashboard | Implemented, embedded in the firmware. Checked in headless Chrome against a *simulated* API |
| Signal processing / protocol / config | Host unit tests: **66/66 pass** |
| Hardware verification | **Not started.** Eye-sensor model and output level unknown. AD8232 jaw detection is experimental. See [hardware/verification-log.md](hardware/verification-log.md) |
| Audio output | **None.** Selections are delivered and acknowledged as `NO_AUDIO`. Nothing is spoken yet |

## How it works

```
Eye-blink IR sensor ─┐                      ┌─────────────────────────┐
AD8232 (jaw)        ─┼─► Main ESP32 ──UDP──►│ Speaker ESP32           │
OLED  ◄──────────────┘    SoftAP "Assistive_Comm"   NC1 + ACK ◄───────┤ audio backend (none yet)│
Phone ──http://192.168.4.1──► dashboard     └─────────────────────────┘
```

* 500 Hz sampling task with filtering, baseline tracking, and a hysteresis +
  duration + cooldown state machine. Natural blinks are rejected by duration.
* NC1 protocol: CRC-checked UDP datagrams, sequence numbers + boot IDs, retries,
  duplicate suppression, heartbeats. A selection counts as successful only when
  the speaker acknowledges it.
* Every calibration value is adjustable live and saved to NVS, with validation.

## Repository layout

```
firmware/
  shared/                       canonical protocol + signal code (host-tested)
  Main_ESP32_UserUnit/          Main unit sketch (+ src/)
  Secondary_ESP32_SpeakerUnit/  Speaker unit sketch (+ src/)
dashboard/index.html            mobile dashboard source (embedded by tools/build_dashboard.py)
tools/                          build_dashboard.py, sync_shared.py, mock_server.py (SIMULATED data)
tests/host/                     PC unit tests (make -C tests/host test)
docs/                           engineering documentation (below)
hardware/verification-log.md    measured hardware results (all PENDING today)
```

## Documentation

0. [**Setup guide: parts, software, flashing**](docs/00-setup-guide.md) · [wiring diagram](hardware/diagrams/wiring.png)
1. [Hardware audit: confirmed vs unknown](docs/01-hardware-audit.md)
2. [System architecture & failure handling](docs/02-architecture.md)
3. [Wiring, pin tables, power](docs/03-wiring.md)
4. [Electrical safety & data handling](docs/04-electrical-safety.md)
5. [Signal processing, AD8232 suitability, calibration](docs/05-signal-processing.md)
6. [Wireless architecture & NC1 protocol](docs/06-wireless-protocol.md)
7. [Audio architecture & options](docs/07-audio-architecture.md)
8. [Dashboard & HTTP API](docs/08-dashboard-and-api.md)
9. [Testing procedures (stages 0–8)](docs/09-testing-procedures.md)
10. [Troubleshooting](docs/10-troubleshooting.md)
11. [Build, flash & configure](docs/11-build-and-flash.md)
- [Software test report](docs/software-test-report.md) · [Presentation outline](docs/presentation-outline.md)
- [Roadmap](ROADMAP.md) · [Changelog](CHANGELOG.md)

## Quick start

```bash
make -C tests/host test                    # host unit tests
cp firmware/Main_ESP32_UserUnit/src/secrets.example.h firmware/Main_ESP32_UserUnit/src/secrets.h
cp firmware/Secondary_ESP32_SpeakerUnit/src/secrets.example.h firmware/Secondary_ESP32_SpeakerUnit/src/secrets.h
# edit both secrets.h files: same Wi-Fi password, 8-63 characters
# then build/flash per docs/11-build-and-flash.md
python3 tools/mock_server.py               # optional: dashboard with SIMULATED data at http://localhost:8000
```

Secrets (`secrets.h`) and biological recordings are git-ignored and must never be committed.
