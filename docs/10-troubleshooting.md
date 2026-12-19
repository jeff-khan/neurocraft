# 10 · Troubleshooting

| Symptom | Likely cause | Check / fix |
|---|---|---|
| Compile error "Missing src/secrets.h" | Secrets file not created | Copy `src/secrets.example.h` to `src/secrets.h` in that sketch |
| Compile error about `Serial0` / unknown types | Wrong board core | Install "esp32 by Espressif" 3.3.x; select a "DOIT ESP32 DEVKIT V1" / ESP32 Dev Module |
| OLED blank, serial says NOT FOUND | Wrong address, wiring, or SH1106 controller | Read the `[i2c] devices found` line. Swap SDA/SCL. Set `kOledI2cAddress`. If it is an SH1106 the driver must change |
| OLED shows garbage shifted by 2 pixels | SH1106 display, not SSD1306 | Needs the SH1106 driver (not yet supported). Record in the audit |
| No `Assistive_Comm` network | AP password invalid (must be 8–63 chars) | Serial shows `[wifi] ERROR`. Fix secrets.h |
| Speaker never online | Password mismatch, or it is out of range | Speaker serial shows repeated `connecting`. Match `NC_AP_PASSWORD` to the Main unit |
| SELECT always "SPEAKER OFFLINE" | No heartbeat received | Speaker serial: is it connected? Gateway 192.168.4.1? |
| SENT - NO AUDIO | Expected: no audio hardware installed | See 07-audio-architecture.md |
| Jaw always `J:LO` | Electrodes off, SDN floating, LO wires swapped | Check the electrode gel/contact. Tie SDN high. Check pins 32/33 |
| Jaw saturated (SENSOR ERROR) | Output stuck at a rail: movement, poor contact, mains interference | Re-seat electrodes, use battery power, shorten leads |
| Eye never triggers | Wrong polarity, threshold too high, divider halves the swing | Live tab: watch activation while closing the eye. Flip polarity. Recalibrate |
| Every blink triggers NEXT | `eyeMin` too short | Increase it above the user's natural blink holds (see "short" log entries) |
| Long closures ignored | Hold exceeds `eyeMax` | Raise or disable (0) |
| Dashboard "disconnected" | Phone left the AP (many phones leave networks without internet) | Disable "switch to mobile data" / confirm "stay connected" |
| Settings lost after power-off | Applied but not saved | Use **Apply & save** (banner warns about unsaved changes) |
| Serial `ovr` (overruns) climbing | Sensor task starved | Report it. Should not happen. Check for added blocking code at priority ≥ 5 |
