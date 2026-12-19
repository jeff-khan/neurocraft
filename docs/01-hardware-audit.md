# 01 · Hardware audit: what is confirmed and what is not

Audit date: 2026-12-19. **No photographs, module labels, datasheets or earlier code
were provided** to the development session. Everything below comes from the
project brief and public manufacturer documentation. Every item marked
**UNVERIFIED** must be confirmed on the actual parts during Stage 1 testing
([09-testing-procedures.md](09-testing-procedures.md)). Record the results in
[`hardware/verification-log.md`](../hardware/verification-log.md).

Status key: **CONFIRMED (doc)** means a manufacturer document states it.
**UNVERIFIED** means it is assumed or only appears on vendor listings.
**UNKNOWN** means no information was available.

## Main unit

| Item | What we know | Status |
|---|---|---|
| ESP32 DevKit V1, 30-pin | Brief says DevKit V1 30-pin. These boards use an ESP32-WROOM-32 module. GPIO34-39 are input-only with no internal pull resistors. ADC2 cannot be used while Wi-Fi is active (Espressif docs). | Board model UNVERIFIED (clones differ: check the silkscreen and the USB-UART chip) |
| AD8232 module | AD8232 IC: supply **2.0–3.5 V**, absolute maximum **3.6 V**. Output swings 0.1 V to Vs−0.1 V. In DC lead-off mode, LOD+/LOD− go HIGH when an electrode is off, with VOH ≈ 2.95 V and VOL ≈ 0.05 V. (ADI AD8232 datasheet.) | IC specs CONFIRMED (doc). Module vendor, pin labels, on-board filter corners and SDN handling UNVERIFIED |
| AD8232 module filter | The common SparkFun-style breakout implements the datasheet's *cardiac monitor* circuit: about 0.5 Hz high-pass and 40 Hz low-pass, gain ≈ 1100. Many clones copy it, but this must be checked. | UNVERIFIED |
| RoboticsBD eye-blink sensor | IR reflective sensor on a glasses frame. Similar vendor listings (e.g. Robocraze) describe **VCC/GND/OUT, 5 V, digital TTL output (0 V / 5 V), HIGH while the eye is closed**. They do **not** show an analog output. | **UNKNOWN** for this exact model. Treated as possibly 5 V digital-only |
| OLED | Brief proposes 0.96" 128×64 SSD1306 I²C at 0x3C. Some boards use 0x3D, and some "SSD1306" boards actually carry an SH1106. | UNVERIFIED. The firmware's boot I²C scan reports the real address |
| Power source | Not specified. | UNKNOWN. A battery is required for human testing (see safety doc) |

## Speaker unit

| Item | What we know | Status |
|---|---|---|
| ESP32 DevKit V1, 30-pin | As above. | UNVERIFIED |
| Audio hardware | Owner confirmed on 2026-12-19: **none acquired yet**. | CONFIRMED: none |
| DFPlayer Mini | Recommended purchase ([07-audio-architecture.md](07-audio-architecture.md)). The code exists but is disabled. | Not present |

## Consequences for the design

1. **Eye sensor input protection.** If the module runs at 5 V, its output can
   reach 5 V. That exceeds the ESP32's 3.6 V absolute maximum. The wiring therefore
   requires a resistor divider on GPIO35 until the output level is measured
   ([03-wiring.md](03-wiring.md)).
2. **Eye sensor mode.** The firmware reads GPIO35 with the ADC either way. With an
   analog output it gets a graded signal. With a digital output it gets two levels,
   and duration-based discrimination of intentional closures still works.
3. **AD8232 at 3.3 V only.** It must never be powered from 5 V (3.6 V absolute maximum).
4. **Jaw detection is experimental.** See the AD8232 suitability analysis in
   [05-signal-processing.md](05-signal-processing.md).
5. **Audio.** The speaker firmware defaults to a no-audio backend and reports
   `NO_AUDIO`. The system never claims a phrase was spoken.

## Information that would close the open items

- Photos of both sides of the eye-blink module (pin labels, chips, potentiometer)
  and its product page or datasheet.
- A photo of the AD8232 board, showing the pin labels and any SDN jumper.
- A photo of the OLED's back (address jumper/resistor).
- The intended battery or power bank.
