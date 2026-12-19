# 00 · Setup guide: parts, software, flashing, first power-up

This is the one-page path from parts on the desk to a running system. The wiring
diagram is [`hardware/diagrams/wiring.png`](../hardware/diagrams/wiring.png). The
full pin tables are in [03-wiring.md](03-wiring.md).
**Nothing here has been tested on hardware yet.** Steps marked ⚠ are checks you
must make on your own parts.

## 1. Parts checklist

### You already have
| Qty | Part | Notes |
|---|---|---|
| 2 | ESP32 DevKit V1 (30-pin) | ⚠ Check the USB connector type (often micro-USB) and the USB chip (CP2102 or CH340) to get the right driver |
| 1 | AD8232 ECG module | ⚠ Photograph the board. Check the SDN pin handling |
| 1 | RoboticsBD eye-blink sensor (with glasses) | ⚠ Model, supply voltage and output type unknown. Measure before wiring |
| 1 | 0.96" 128×64 I²C OLED | ⚠ Address confirmed by the boot I²C scan |

### Needed extras for the current build
| Qty | Part | Why |
|---|---|---|
| 1 | **10 kΩ resistor** (¼ W) | Eye-sensor divider, top |
| 1 | **15 kΩ resistor** (¼ W) | Eye-sensor divider, bottom (5 V → 3.0 V at GPIO35) |
| 1 | 100 nF ceramic capacitor (optional) | GPIO34 to GND if the jaw signal is noisy |
| 1 | 3-lead electrode cable for the AD8232 (3.5 mm) | Usually supplied with the module |
| 1 pack | Disposable Ag/AgCl gel electrodes (snap type) | Fresh electrodes every session |
| 2 | USB power banks, ≥ 1 A, **without** low-current auto-off | Battery operation is mandatory with electrodes on a person |
| 2 | USB **data** cables (not charge-only) | Flashing |
| 1 | Breadboard + male-female / male-male jumper wires | Prototype wiring |
| 1 | Multimeter | Mandatory voltage checks |

### Later, for spoken audio (recommended: DFPlayer, see 07-audio-architecture.md)
| Qty | Part |
|---|---|
| 1 | DFPlayer Mini |
| 1 | microSD card ≤ 32 GB, FAT32 |
| 1 | Speaker, 4–8 Ω, < 3 W |
| 1 | 1 kΩ resistor (ESP32 TX → DFPlayer RX) |
| 1 | 100–470 µF electrolytic capacitor (DFPlayer supply) |

## 2. Software installation (Arduino IDE 2)

1. Install **Arduino IDE 2** and the USB driver for your board's chip (CP210x or CH340).
2. *File → Preferences → Additional boards manager URLs*:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. *Tools → Board → Boards Manager*: install **esp32 by Espressif Systems, version 3.3.x**
   (compiled and checked with 3.3.13).
4. *Tools → Manage Libraries*: install **Adafruit SSD1306** and click "Install all" so
   **Adafruit GFX Library** and **Adafruit BusIO** come with it.
   (DFRobotDFPlayerMini is only needed later for the DFPlayer.)

## 3. Board settings (both ESP32s)

| Setting | Value |
|---|---|
| Board | **DOIT ESP32 DEVKIT V1** (or "ESP32 Dev Module") |
| Upload Speed | 921600 (use 115200 if uploads fail) |
| Port | the board's COM / /dev/ttyUSB port |
| Serial Monitor | **115200 baud**, line ending "Newline" |

If upload stops at "Connecting....", hold the board's **BOOT** button until writing starts.

## 4. Flash the firmware

Unzip `NeuroCraft_Firmware_v0.1.0.zip` (or use the repo's `firmware/` folder).
Keep each sketch folder intact, because the `src/` subfolder must stay next to the `.ino`.

**Main unit**
1. Open `Main_ESP32_UserUnit/Main_ESP32_UserUnit.ino`.
2. Edit `src/secrets.h`: set `NC_DEFAULT_AP_PASSWORD` to your own 8–63 character password.
   (If `secrets.h` is missing, copy `secrets.example.h` to `secrets.h`.)
3. Upload with **no sensors wired and no person attached**.
4. Serial Monitor should show: config loaded, `[i2c] devices found`, `SoftAP 'Assistive_Comm' started`.

**Speaker unit**
1. Open `Secondary_ESP32_SpeakerUnit/Secondary_ESP32_SpeakerUnit.ino`.
2. Edit `src/secrets.h`: `NC_AP_PASSWORD` must be **the same** password.
3. Upload. Serial shows `backend: NONE`, then `connected: IP 192.168.4.x … gateway 192.168.4.1`
   once the Main unit is on. The onboard LED goes from blinking to solid.

## 5. Wire and check (power off while wiring)

1. ⚠ Power the eye sensor alone and measure OUT with the eye open and closed.
   Write the values in `hardware/verification-log.md`. If OUT can exceed 3.3 V,
   the 10k/15k divider is required (assume it is until measured).
2. Wire the OLED, then power up and type `i2c` in the Serial Monitor. Note the
   address. Only `0x3C` works without a code change.
3. Wire the AD8232 to **3V3** (never 5 V). ⚠ Measure 3.0–3.5 V at its supply pin.
   With electrodes unplugged, the dashboard should show "Leads: OFF".
4. Wire the eye sensor through the divider to GPIO35.

## 6. First system check (no electrodes yet)

1. Phone → Wi-Fi **Assistive_Comm** → browser **http://192.168.4.1**.
2. Home tab: press **Test NEXT** and check that the OLED phrase changes and wraps
   after the last phrase.
3. Press **Test SELECT**. The OLED should show SENDING, then **SENT - NO AUDIO**
   (correct with no audio hardware). The Speaker tab shows a measured RTT.
4. Switch the speaker off. Within about 4 s the OLED shows SPEAKER OFFLINE, and
   NEXT still works.
5. Live tab: wear the eye sensor and watch the activation trace while blinking
   and holding the eyes closed.

## 7. Calibration and human testing

Follow [04-electrical-safety.md](04-electrical-safety.md) (battery only, no USB to
a PC), then [05-signal-processing.md §6](05-signal-processing.md) and the staged
tests in [09-testing-procedures.md](09-testing-procedures.md). Record every result
in `hardware/verification-log.md`.
