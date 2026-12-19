# 08 · Mobile dashboard and HTTP API

Connect the phone to Wi-Fi **Assistive_Comm** and open **http://192.168.4.1**.
The page is one self-contained HTML file (no internet needed). It is stored gzipped
in the firmware (about 12 KB), generated from `dashboard/index.html` by
`tools/build_dashboard.py`.

| Tab | Contents |
|---|---|
| Home | Current phrase, status, unit health, last selection result, **Test NEXT / Test SELECT**, event log |
| Live | 5-second graphs (50 Hz) with hover readout. Eye: activation vs threshold/release, or filtered vs baseline. Jaw: envelope vs threshold/release, or raw. Raw/filtered/baseline/deviation/threshold values, lead-off status, noise floor, event counters |
| Calibrate | Two-step assistant (rest, events) with suggested thresholds, baseline capture/reset, raw recording statistics |
| Settings | Every detection parameter with validation. Apply (RAM) or Apply & save (NVS). Reload saved. Restore defaults |
| Phrases | Add, edit, delete, reorder, assign audio track numbers, with a warning that audio files are separate |
| Speaker | Link state, audio backend state, RSSI, volume, play any phrase, ping, **measured round-trip times** |
| System | Uptime, heap, actual sample rate, overruns, clients, poll latency, Wi-Fi password, reboot |

Live data uses **polling** (5 Hz) rather than WebSockets. That keeps the
firmware on the bundled `WebServer` library (no third-party async stack). Each
response includes every 50 Hz history sample since the last poll, so graphs are
gap-free. Serving the dashboard never affects sampling, because the sensor task
runs independently.

## API (all JSON responses; POST bodies are `application/x-www-form-urlencoded`)

| Method | Path | Parameters | Result |
|---|---|---|---|
| GET | `/` | | Dashboard (gzip) |
| GET | `/api/telemetry` | `since` = last history seq | Live snapshot + history + event log |
| GET | `/api/config` | | Full configuration, phrases, limits, load report |
| POST | `/api/config` | any of `eyeThr eyeRel eyeMin eyeMax eyeRelMs eyeCool eyeSmooth eyeBase eyeAdapt eyePol eyeEn jawThr jawRel jawMin jawMax jawRelMs jawCool jawEnv jawBase jawAdapt jawEn vol`, `save=1` | Validated as a whole; rejected with a reason if any field is invalid |
| POST | `/api/config/action` | `action=save|reload|defaults` (`save=1` with defaults) | |
| POST | `/api/phrases` | `count`, `p0..pN` text, `t0..tN` track, `save=1` | |
| POST | `/api/calibrate` | `action=start|stop|capture|reset`, `ch=eye|jaw` | |
| POST | `/api/test` | `event=next|select` | Injects the event through the same queue as the sensors |
| POST | `/api/speaker` | `action=ping` / `action=play&id=N` / `action=volume&value=V[&save=1]` | |
| POST | `/api/wifi` | `password` (8–63) | Stored in NVS. Takes effect after reboot |
| POST | `/api/reboot` | | |

Errors return `{"ok":false,"error":"..."}` with HTTP 400/404/409/500/503.

## Configuration persistence

* Each value is stored under its own NVS key (namespace `neurocraft`). A new
  firmware that adds a setting keeps all existing ones, and the new one gets its default.
* On boot, the merged result is validated. If it is invalid, **defaults are used,
  the reason is shown** (dashboard Settings and serial), and the saved data is left
  as-is until the next save.
* "Restore defaults & save" erases the saved calibration but keeps the Wi-Fi password.
* Unsaved changes are flagged on Home/Settings and lost at power-off, by design.

## Developing the dashboard without hardware

`python3 tools/mock_server.py` serves the page with a **simulated** API. Every
page then shows a "SIMULATED DATA" banner. After editing `dashboard/index.html`,
run `python3 tools/build_dashboard.py` and rebuild the firmware.
