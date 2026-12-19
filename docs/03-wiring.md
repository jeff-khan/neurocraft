# 03 · Wiring and pin assignments

> **Read [04-electrical-safety.md](04-electrical-safety.md) before connecting
> electrodes to anyone.** Wire and check everything with no person attached first.

Status key: **APPROVED-DESIGN** = checked against manufacturer documentation, still
needs a multimeter check on the real parts. **PENDING** = depends on an unverified
module detail. Nothing here has been measured on hardware yet. Record
measurements in [`hardware/verification-log.md`](../hardware/verification-log.md).

## Main ESP32 (User Unit)

| # | Component | Module pin | ESP32 pin | Electrical requirement | Purpose | Status | Extra circuitry |
|---|---|---|---|---|---|---|---|
| 1 | OLED | VCC | 3V3 | Many 0.96" modules accept 3.3–5 V (on-board regulator). 3.3 V is the safe choice because it keeps SDA/SCL pull-ups at 3.3 V | Display power | PENDING (check module) | None |
| 2 | OLED | GND | GND | Common ground | | APPROVED-DESIGN | |
| 3 | OLED | SDA | GPIO21 | 3.3 V I²C. Pull-ups are normally on the OLED board | I²C data | APPROVED-DESIGN | None if the board has pull-ups (boot scan confirms) |
| 4 | OLED | SCL | GPIO22 | as above | I²C clock | APPROVED-DESIGN | |
| 5 | AD8232 | 3.3V | 3V3 | **2.0–3.5 V, abs max 3.6 V. Never connect to 5 V/VIN** | Front-end power | APPROVED-DESIGN | None |
| 6 | AD8232 | GND | GND | Common ground | | APPROVED-DESIGN | |
| 7 | AD8232 | OUTPUT | GPIO34 (ADC1_CH6) | Output is 0.1 V to Vs−0.1 V, so ≤ 3.2 V at 3.3 V supply. Safe for the ESP32. ADC1 works with Wi-Fi on | Analog signal | APPROVED-DESIGN | None. Optional 100 nF from GPIO34 to GND near the ESP32 if noisy |
| 8 | AD8232 | LO+ | GPIO32 | Logic output, VOH ≈ 2.95 V at 3.3 V supply | Lead-off (+IN) | APPROVED-DESIGN | None (no internal pull enabled) |
| 9 | AD8232 | LO− | GPIO33 | as above | Lead-off (−IN) | APPROVED-DESIGN | |
| 10 | AD8232 | SDN | not connected | Active-low shutdown. Many breakouts pull it high on board | | PENDING | If your board has no pull-up, tie SDN to 3V3 |
| 11 | Eye sensor | VCC | VIN (5 V from USB/battery) **or** 3V3 | Vendor listings say 5 V. Do **not** assume 3.3 V works | Sensor power | PENDING | |
| 12 | Eye sensor | GND | GND | Common ground | | APPROVED-DESIGN | |
| 13 | Eye sensor | OUT (analog or digital) | GPIO35 (ADC1_CH7) via divider | Must be **≤ 3.3 V at the pin**. A 5 V-powered module can output 5 V, and the ESP32 absolute maximum is 3.6 V | Eye signal | PENDING | **Divider: 10 kΩ from OUT to GPIO35, 15 kΩ from GPIO35 to GND** (5 V becomes 3.0 V). Remove only after measuring OUT ≤ 3.3 V in every state |

Pins deliberately **not** used: strapping pins GPIO0, 2, 5, 12, 15; GPIO6–11
(flash); ADC2 pins (unusable with Wi-Fi). GPIO34/35 are input-only, which suits
these signals.

### Main unit diagram

```
                     ESP32 DevKit V1 (30-pin)
                  +---------------------------+
   OLED VCC ------| 3V3                   VIN |------ Eye sensor VCC (5 V)*
   AD8232 3.3V ---| 3V3                   GND |------ common GND (OLED, AD8232, eye)
                  |                           |
   AD8232 OUTPUT -| GPIO34              GPIO21|------ OLED SDA
   Eye divider ---| GPIO35              GPIO22|------ OLED SCL
   AD8232 LO+ ----| GPIO32                    |
   AD8232 LO- ----| GPIO33                    |
                  +-------------[USB]---------+
                                 |
                     battery power bank ONLY when electrodes are on a person

   Eye sensor OUT --[10k]--+-- GPIO35
                           |
                         [15k]
                           |
                          GND
   * or 3V3 if the module's documentation confirms 3.3 V operation
```

Electrodes connect to the AD8232's 3.5 mm jack or RA/LA/RL pads. Suggested jaw
placement for experiments: two electrodes over the masseter muscle on one side,
about 2 cm apart along the muscle, and the reference (RL) electrode on a bony
point such as the mastoid or collarbone. This placement is a hypothesis to test,
not a validated montage.

## Secondary ESP32 (Speaker Unit)

With the current hardware (no audio module) only the board and power are needed.

| # | Component | Module pin | ESP32 pin | Requirement | Purpose | Status |
|---|---|---|---|---|---|---|
| 1 | Onboard LED | - | GPIO2 | On-board | Link status | PENDING (most DevKit V1 boards) |

### Planned DFPlayer Mini wiring (only after the module is acquired)

From the DFRobot DFPlayer Mini wiki. **Not yet verified on hardware.**

| Component | Module pin | ESP32 pin | Requirement | Purpose | Extra |
|---|---|---|---|---|---|
| DFPlayer | VCC | VIN (5 V) | Wiki: 3.2–5.0 V | Power | 100–470 µF electrolytic across VCC/GND near the module helps against pops/brown-outs |
| DFPlayer | GND | GND | | | |
| DFPlayer | RX | GPIO17 (TX2) | 3.3 V UART level from the ESP32 | Commands | **1 kΩ series resistor** (DFRobot recommendation) |
| DFPlayer | TX | GPIO16 (RX2) | Must be ≤ 3.3 V: measure it before connecting | Status | |
| DFPlayer | BUSY | GPIO4 (optional) | Low while playing (wiki) | Playback detect | |
| DFPlayer | SPK_1 / SPK_2 | speaker | Wiki: < 3 W speaker, 4–8 Ω | Audio | Do not ground either speaker lead |

## Power

| Rail | Consumers | Source |
|---|---|---|
| Main 5 V (USB/VIN) | ESP32 board regulator, eye sensor (if 5 V) | USB **power bank** during human testing |
| Main 3V3 (board regulator) | ESP32, AD8232, OLED | DevKit regulator |
| Speaker 5 V | ESP32, DFPlayer (future) | Separate power bank or USB supply (no electrodes on this unit) |

Current draw has **not been measured**. Wi-Fi transmit bursts on an ESP32 can
reach a few hundred mA (Espressif figures), so use a power bank that can supply
at least 1 A and that does not auto-switch-off at low load. Measure the draw in
Stage 1 and record it.

**Common ground:** everything on the Main unit shares one ground, which is
required for the single-ended ADC measurements. The two units share **no** wires.
They are linked only by Wi-Fi, which also keeps the speaker's supply away from
the electrodes.
