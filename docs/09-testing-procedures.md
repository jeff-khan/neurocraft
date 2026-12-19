# 09 · Testing and validation procedures

Test in stages and never skip ahead. Record **every** result, including failures,
in [`hardware/verification-log.md`](../hardware/verification-log.md). Write down
what you measured, not what you expected. Software-only test results live in
[software-test-report.md](software-test-report.md).

Safety: stages that put electrodes on a person must follow
[04-electrical-safety.md](04-electrical-safety.md) (battery only, no USB to a computer).

## Stage 0 – Software build

1. Install the toolchain ([11-build-and-flash.md](11-build-and-flash.md)).
2. `make -C tests/host test` → all host tests pass.
3. Both sketches compile with no errors.

## Stage 1 – Hardware verification (no person attached)

| # | Check | How | Pass criterion |
|---|---|---|---|
| 1.1 | Board models | Read the module markings (ESP32-WROOM-32?) and the USB chip | Recorded |
| 1.2 | Eye sensor identity | Photograph both sides. Note the chips, pin labels, potentiometer | Recorded. Analog pin present? |
| 1.3 | Eye sensor supply | Datasheet/product page; power at the documented voltage only | Documented supply voltage |
| 1.4 | Eye sensor output level | Power the sensor alone. Multimeter on OUT with eye open/closed (or IR path blocked/unblocked) | Record V_low, V_high. If > 3.3 V, the divider is mandatory |
| 1.5 | Divider | Measure GPIO35 node with OUT high | ≤ 3.3 V |
| 1.6 | AD8232 supply | Measure at the module's 3.3 V pin | 3.0–3.5 V |
| 1.7 | AD8232 output idle | Electrodes unconnected: LO+/LO− high? OUTPUT voltage | LO pins ≈ 3 V when leads off |
| 1.8 | OLED address | Flash Main firmware, read the boot `[i2c] devices found:` line | Address recorded. If not 0x3C, change `kOledI2cAddress` |
| 1.9 | Current draw | USB power meter on each unit (idle, Wi-Fi active) | Recorded |
| 1.10 | Approved wiring | Fill the table in 03-wiring.md with measured values | All PENDING items resolved |

## Stage 2 – Sensor acquisition

Use serial `plot eye` / `plot jaw` with Arduino IDE 2 Serial Plotter, **only with
no electrodes on a person**. For jaw signals on a person, run on battery and use
the dashboard Live tab.

| # | Test | Record |
|---|---|---|
| 2.1 | Eye: sensor worn, eyes open 30 s | baseline, noise (dashboard filtered value spread) |
| 2.2 | Eye: 10 natural blinks | peak activation, approximate duration (hold ms shown in the event log as "short") |
| 2.3 | Eye: 10 deliberate 1 s closures | peak activation, hold ms |
| 2.4 | Jaw: electrodes on, relaxed 30 s | raw baseline, noise floor, saturation? |
| 2.5 | Jaw: 10 firm clenches ~1 s | envelope peak, hold ms, saturation? |
| 2.6 | Jaw: talking, swallowing, head turn, chewing (10 each) | envelope peaks |
| 2.7 | Repeatability | Repeat 2.1–2.6 after re-fitting the sensor/electrodes |

**Decision point:** if 2.5 peaks do not clearly exceed 2.4–2.6, the AD8232 channel
is unsuitable as wired. Report it and evaluate the alternative in 05-signal-processing.md.

## Stage 3 – Signal processing

| # | Test | Pass criterion (set targets with the user and caregiver) |
|---|---|---|
| 3.1 | Calibration assistant on each channel | Suggestion produced (not "insufficient separation") |
| 3.2 | 20 natural blinks | 0 NEXT events (all "short" in the log) |
| 3.3 | 20 deliberate closures | Count NEXT. Record the success rate |
| 3.4 | Eyes closed 5 s | 0 NEXT ("too long") |
| 3.5 | Hold beyond cooldown | Exactly 1 event per hold |
| 3.6 | 20 clenches | Count SELECT. Record |
| 3.7 | 5 min of conversation/eating without intent | Count false NEXT and SELECT |
| 3.8 | Leads off mid-session | `J:LO`, no SELECT |
| 3.9 | Baseline drift: 15 min session | Record whether thresholds still work |

## Stage 4 – OLED

Phrase text readable (long phrases wrap to small font). Position `n/N` correct.
NEXT wraps from last to first. Status messages appear: SYSTEM READY, CALIBRATING,
NEXT PHRASE, SELECTING..., SENDING, SENT - NO AUDIO / SENT SUCCESSFULLY,
SPEAKER OFFLINE, JAW LEADS OFF, SENSOR ERROR. The indicators AP#, SPK/SPK-/SPK?,
E, J/J:LO are correct. Display unplugged at boot → system still works (serial
reports "NOT FOUND").

## Stage 5 – Speaker unit alone

*Current hardware:* power the speaker unit and check its serial log: `backend: NONE`,
Wi-Fi retries with backoff while the Main unit is off, `status` command output.
*After DFPlayer installation:* serial `play 1` … `play 6` each play the correct
file. `vol 0/15/30`. Missing file (e.g. `play 99`) → audio error reported. SD
removed → NO_MEDIA.

## Stage 6 – Wi-Fi integration

| # | Test | Pass criterion |
|---|---|---|
| 6.1 | Main boots, speaker joins | Speaker serial shows DHCP IP and gateway 192.168.4.1. Dashboard Speaker tab shows Online |
| 6.2 | Test SELECT ×20 | 20 ACKs. With no audio: OLED shows SENT - NO AUDIO. Record min/avg/max RTT from the Speaker tab |
| 6.3 | Duplicate protection | Speaker serial shows "duplicate SEL … not replayed" when a retry occurs (provoke by moving the speaker far away), and no double playback |
| 6.4 | Speaker power-cycled | Main shows SPEAKER OFFLINE within ~3.5 s, then Online after rejoin. The restart counter increments |
| 6.5 | Main power-cycled | Speaker reconnects (backoff). The next SELECT is not treated as a duplicate |
| 6.6 | Speaker off, user selects | SELECT fails within about 1 s, SPEAKER OFFLINE shown, navigation keeps working, sample-rate overruns do not increase |
| 6.7 | Range / walls | Record RSSI and failures at the distances you need |

## Stage 7 – Mobile dashboard

Phone connects with the password. The page loads. Live values update (connection
label "live"). Changing a threshold applies immediately. An invalid value (e.g.
release ≥ threshold) is rejected with a message. Apply & save → power-cycle →
the value persists. Restore defaults works. The phrase add/edit/reorder/delete
shows on the OLED. Test NEXT/SELECT work. Closing the phone has no effect on the user.

## Stage 8 – Full integration

Eye closure → NEXT → OLED updates → jaw clench → SELECT → Wi-Fi → speaker ACK →
(audio when hardware exists). Measure:

* End-to-end success rate over at least 30 intended selections.
* False selections per 10 minutes of normal activity.
* Link RTT (dashboard). For *perceived* latency (release → sound), film the user
  and the speaker together and count frames. This is only possible once audio exists.

Report only measured numbers. "Not measured" is an acceptable entry.
