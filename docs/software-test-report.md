# Software test report

This report covers **software only**. Hardware verification is tracked separately in
[`hardware/verification-log.md`](../hardware/verification-log.md). At the time of
writing **no hardware test has been performed**.

## 2026-12-19 — initial implementation (v0.1.0)

| Test | Environment | Result |
|---|---|---|
| Host unit tests (`make -C tests/host test`): detector state machine, EMA/statistics, eye and jaw channel pipelines on synthetic signals, NC1 encode/parse/CRC/strict fields, duplicate filter, config validation, circular navigation | Linux, g++ (C++17, `-Wall -Wextra -Werror`, AddressSanitizer + UBSan) | **66 passed, 0 failed** |
| Compile Main_ESP32_UserUnit | arduino-cli 1.1.1, esp32 core 3.3.13, FQBN esp32doit-devkit-v1, `--warnings all` | **Success, 0 warnings.** Flash 1,047,801 B (79%), RAM 56,952 B (17%) |
| Compile Secondary_ESP32_SpeakerUnit (NONE backend) | same | **Success.** Flash 933,901 B (71%), RAM 47,928 B (14%) |
| Compile Secondary_ESP32_SpeakerUnit with `-DNC_AUDIO_BACKEND=1` (DFPlayer) | same + DFRobotDFPlayerMini 1.0.6 | **Success** |
| Dashboard JavaScript syntax | `node --check` | Pass |
| Dashboard rendering (Home, Live, Settings, Phrases, Calibrate) | Headless Chrome, 390×844 viewport, against `tools/mock_server.py` (**simulated data**) | Renders. Graphs + hover tooltip work. No JS errors (one 404 for the missing favicon) |

### What these results do **not** show

* Nothing has run on an ESP32 yet. Timing (500 Hz sampling, overruns), Wi-Fi
  behaviour, NVS persistence, OLED output and HTTP handling are untested on target.
* The synthetic detector tests show the state machine logic is correct. They say
  nothing about whether real eye or jaw signals can be separated.
* The dashboard check used simulated data.
