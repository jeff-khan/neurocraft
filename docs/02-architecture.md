# 02 · System architecture

```mermaid
flowchart LR
  subgraph User["User (no hands needed)"]
    EYE((Eye closure))
    JAW((Jaw clench))
  end
  subgraph MAIN["Main ESP32 - User Unit"]
    S[Sensor task 500 Hz\ncore 1, priority 5] --> D[Eye & jaw detectors\nstate machines]
    D -->|NEXT / SELECT queue| A[App loop]
    A --> O[OLED 128x64]
    A --> L[NC1 link\nUDP + ACK + retry]
    A <--> W[WebServer :80\n/api/*]
    A <--> N[(NVS config)]
  end
  subgraph SPK["Secondary ESP32 - Speaker Unit"]
    R[NC1 receiver\nCRC, dedup] --> AU[Audio backend\nNONE / DFPlayer]
    R -->|ACK| L
    HB[Heartbeat 1 Hz] --> L
  end
  PHONE[Phone browser\nhttp://192.168.4.1] <--> W
  EYE -.IR reflect.-> S
  JAW -.AD8232.-> S
  L <-->|Wi-Fi SoftAP\nAssistive_Comm| R
```

## Responsibilities

| Unit | Responsibilities | Firmware |
|---|---|---|
| Main ESP32 | Signal acquisition, filtering, baseline, intentional-event detection, phrase navigation, OLED, SoftAP, dashboard + API, NVS config, NC1 sender, link monitoring, diagnostics | `firmware/Main_ESP32_UserUnit/` |
| Secondary ESP32 | Wi-Fi station, NC1 receiver, validation, duplicate suppression, phrase→track mapping, audio, volume, ACK, heartbeat, reconnection | `firmware/Secondary_ESP32_SpeakerUnit/` |
| Phone | Caregiver/technician configuration only: live signals, calibration, thresholds, phrases, speaker tests | `dashboard/index.html` (served by the Main unit) |

The phone is never needed for normal communication. If the phone or dashboard
disconnects, nothing changes for the user.

## Main-unit software modules

| Module | File(s) | Notes |
|---|---|---|
| Hardware constants | `src/board_config.h` | Only place pins are defined |
| Configuration model + validation | `src/nc_config.*` | Pure C++, host-tested |
| Persistent storage | `src/config_store.*` | Preferences/NVS. Per-key, so firmware upgrades keep old values |
| Sensor acquisition, filtering, baseline, detection | `src/sensors.*`, `shared/nc_signal.*` | Dedicated FreeRTOS task (see below) |
| Event management + navigation | `src/app.*`, `src/phrase_navigator.h` | Circular navigation |
| OLED UI | `src/display.*` | Optional at runtime. The system runs headless if the OLED is missing |
| Wi-Fi AP | `src/app.cpp` (`startAccessPoint`) | |
| Web server + API | `src/web_api.*`, `src/dashboard_html.h` | Bundled `WebServer` library, so no async-library dependency |
| Speaker link | `src/speaker_link.*`, `shared/nc_protocol.*` | Non-blocking UDP, ACK, retries, heartbeat monitor |
| Diagnostics | serial `status`/`plot`/`i2c`, dashboard System tab | |

### Why a separate sensor task

Duration is the main thing that separates an intentional eye closure from a
natural blink, so the sampling interval must be regular. An SSD1306 frame push
takes about 25 ms at 400 kHz I²C, and HTTP handling can take several ms, so
sampling in `loop()` would jitter by tens of milliseconds. The sensor task runs
on core 1 at priority 5 using `vTaskDelayUntil` (2 ms period). Wi-Fi runs on
core 0. The task never blocks on the network or the display. It talks to
`loop()` through a FreeRTOS queue (events) and a spinlock-protected snapshot
(telemetry, history, configuration). Missed periods are counted as *overruns*
and shown on the dashboard, so timing problems show up instead of going unnoticed.

## Failure handling

| Failure | Behaviour |
|---|---|
| Eye sensor disconnected | Cannot be detected reliably: GPIO35 has no pull resistor, and the divider pulls it to 0 V, which looks the same as "eye open" on a digital module. The dashboard shows a "flat at 0 V" hint. The upper-rail saturation warning (>200 ms) is shown as `E!` / SENSOR ERROR. |
| Jaw electrodes off | AD8232 LO+/LO− high. The detector is held in reset, no SELECT can occur, and the OLED shows `J:LO` / JAW LEADS OFF |
| Abnormal readings | ADC rail detection (saturation) on both channels, shown as SENSOR ERROR |
| Noisy signals / false detection | Hysteresis, minimum/maximum hold, release confirmation, cooldown, re-arm only after release. Each channel can be disabled from the dashboard |
| Wi-Fi link loss / speaker offline | Heartbeat timeout (3.5 s) shows SPEAKER OFFLINE. SELECT fails quickly with a clear message. Sensing and navigation continue |
| Speaker restart | New speaker boot ID detected and counted. The speaker reconnects with backoff |
| Main restart | New main boot ID, so the speaker's duplicate filter resets correctly |
| Speaker module unavailable / missing file | ACK `NO_AUDIO` / `AUDIO_ERROR` / `BAD_PHRASE`, shown on the OLED and dashboard |
| Dashboard disconnected | No effect on the user. The dashboard shows "disconnected" |
| Invalid calibration parameters | Rejected with a specific message. The running config is unchanged |
| Power interruption | Saved config reloads from NVS. Unsaved changes are flagged on the dashboard |
