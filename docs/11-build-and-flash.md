# 11 · Build, flash and configure

## Toolchain (verified versions)

These are the versions the firmware was actually compiled against on 2026-12-19:

| Component | Version |
|---|---|
| Arduino core | **esp32 by Espressif Systems 3.3.13** (board manager URL `https://espressif.github.io/arduino-esp32/package_esp32_index.json`) |
| Board | `DOIT ESP32 DEVKIT V1` (FQBN `esp32:esp32:esp32doit-devkit-v1`) |
| Adafruit SSD1306 | 2.5.18 |
| Adafruit GFX Library | 2.0.1 |
| Adafruit BusIO | 1.17.4 (dependency) |
| DFRobotDFPlayerMini | 1.0.6 (only for the DFPlayer backend) |
| Bundled with the core | WiFi, WebServer, Preferences, Wire |

Core 4.x exists but was **not** tested. Stay on 3.3.x unless you re-run the compile checks.

## Arduino IDE 2

1. *File → Preferences → Additional boards manager URLs*: add the Espressif URL above.
2. *Boards Manager*: install **esp32** 3.3.x.
3. *Library Manager*: install **Adafruit SSD1306** (accept "install all" for GFX/BusIO).
4. Main unit: open `firmware/Main_ESP32_UserUnit/Main_ESP32_UserUnit.ino`. Copy
   `src/secrets.example.h` to `src/secrets.h` and set `NC_DEFAULT_AP_PASSWORD`.
5. Speaker unit: open `firmware/Secondary_ESP32_SpeakerUnit/Secondary_ESP32_SpeakerUnit.ino`.
   Copy `src/secrets.example.h` to `src/secrets.h` and set the **same** password.
6. Board **DOIT ESP32 DEVKIT V1**, select the port, Upload. Serial Monitor at 115200 baud.

## arduino-cli

```bash
arduino-cli core install esp32:esp32@3.3.13 \
  --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install "Adafruit SSD1306" "Adafruit GFX Library"
arduino-cli compile --fqbn esp32:esp32:esp32doit-devkit-v1 firmware/Main_ESP32_UserUnit
arduino-cli upload  --fqbn esp32:esp32:esp32doit-devkit-v1 -p /dev/ttyUSB0 firmware/Main_ESP32_UserUnit
```

## Editing shared code / dashboard

* Protocol and signal code: edit `firmware/shared/`, then run `python3 tools/sync_shared.py`.
* Dashboard: edit `dashboard/index.html`, then run `python3 tools/build_dashboard.py`.
* Run `make -C tests/host test` before committing. CI checks all three.

## First-boot configuration

1. Power the Main unit. The OLED shows the first phrase and status.
2. Phone → Wi-Fi `Assistive_Comm` → http://192.168.4.1.
3. System tab → change the Wi-Fi password if the default from secrets.h is weak
   (then update the speaker's secrets.h and reflash it).
4. Calibrate tab → calibrate each channel → Settings → **Apply & save**.

## Serial commands

Main (115200): `help`, `status`, `plot eye`, `plot jaw`, `plot off`, `next`,
`select`, `i2c`, `config`, `ping`, `reboot`.
Speaker (115200): `status`, `play <1-255>`, `vol <0-30>`.
