# 05 · Signal processing, detection and calibration

All numbers in this document are **design choices or experimental starting
points**. None of them has been validated on a person yet. The thresholds that
matter must come from calibration on the actual user, sensor and electrode placement.

## 1. Acquisition

| Parameter | Value | Reason |
|---|---|---|
| Sample rate | 500 Hz per channel (2 ms, `vTaskDelayUntil`) | More than 10× the AD8232 module's expected 40 Hz low-pass, and fine-grained enough to time holds to a few ms |
| ADC | 12-bit, 11 dB attenuation, ADC1 only | ADC1 keeps working with Wi-Fi on. 11 dB gives the widest input range. ESP32 ADC linearity is poor near both ends, which is acceptable for threshold detection |
| History for dashboard | 50 Hz (every 10th sample), 256-sample ring | Enough for visual inspection. Detection always uses the full 500 Hz stream |

## 2. Eye-blink channel (NEXT)

```
raw ADC → EMA smoothing (τ = eyeSmooth) → filtered
filtered → slow EMA baseline (τ = eyeBase; adapts only while IDLE and below release)
activation = polarity × (filtered − baseline)
activation → EventDetector
```

* **Polarity** handles either direction. Vendor listings for similar modules say
  the output is HIGH while the eye is closed, which corresponds to polarity +1.
* **Baseline freezing**: the baseline only adapts while the detector is idle and
  the activation is below the release level. A deliberate one-second closure is
  therefore not absorbed into the baseline.
* **Digital-output modules**: the signal is two-level (0 V / ≈3 V after the
  divider). Thresholds still work, and the *duration* rules do the discrimination.

### Why duration is the key feature

The IR sensor measures eyelid position, not intent. Natural blinks are short
(the literature commonly reports roughly 100–400 ms). The design therefore asks for
a **deliberate closure held longer than `eyeMin`** (default 600 ms). Holds longer
than `eyeMax` (default 3 s) are ignored, which covers resting with eyes closed or
dozing. Both limits must be tuned per user. Some users blink slowly, and some
cannot hold a closure for long.

## 3. Jaw channel (SELECT) and AD8232 suitability

### What the AD8232 is

The AD8232 is a single-lead **ECG** front end (Analog Devices). Typical breakout
boards implement the datasheet's cardiac-monitor circuit: about **0.5 Hz two-pole
high-pass, 40 Hz two-pole low-pass, gain ≈ 1100**, output centred on a mid-supply
reference. Supply is 2.0–3.5 V. LOD+/LOD− flag disconnected electrodes in DC mode.

### Why jaw EMG is uncertain with it

| Factor | Effect |
|---|---|
| Bandwidth | Surface EMG power is mostly in the tens to hundreds of Hz (commonly cited as ~20–450 Hz). A 40 Hz low-pass removes most of it. Only the low end, plus some roll-off leakage, reaches the output |
| Gain ≈ 1100 | Even the attenuated EMG remnant may be visible. A strong clench or electrode movement can also drive the output to the rails (detected as saturation) |
| Motion artifact | Clenching moves the skin and electrodes, which produces low-frequency shifts inside the passband. The detector may respond to this artifact as much as to EMG. For a *selection switch* that may be acceptable if it is repeatable, but it is not EMG measurement |
| Baseline drift | The 0.5 Hz high-pass removes slow drift. The firmware also tracks the baseline (τ = 1 s) |
| Interference | 50/60 Hz mains pickup sits just above the 40 Hz corner and is only partly attenuated. Battery operation and short leads help. It shows up in the dashboard's noise floor |
| Other disturbances | Talking, swallowing, chewing and head movement will also produce activity. The duration, cooldown and threshold rules reduce false selections but cannot eliminate them |

**Verdict before testing:** the AD8232 may give a usable *activity indicator* for
a firm clench, but there is no basis to call it a reliable jaw-EMG sensor. Stage 2
and 3 tests decide. Accept the channel only if the calibration assistant shows
clear separation between rest and clench, *and* false-trigger testing (talking,
swallowing, head turns) passes.

**If it fails:** the proposed alternative is a dedicated surface-EMG module whose
filtering suits muscle signals and which outputs a rectified envelope (for example
the MyoWare 2.0 Muscle Sensor; check its current documentation for supply range
and output before buying). The firmware's jaw channel already works on an
envelope, so the change would be small. It will not be swapped silently: the owner
decides after seeing the measurements.

### Processing

```
raw ADC (AD8232 OUTPUT)
  → baseline = slow EMA of raw (τ = jawBase, adapts only while IDLE)   [high-pass]
  → deviation = raw − baseline
  → envelope = EMA(|deviation|) (τ = jawEnv)                              [rectify + smooth]
  → EventDetector (threshold/release on the envelope)
LO+ or LO− high → detector held in reset, envelope forced to 0, no SELECT possible
noise floor = slow EMA of the envelope while IDLE (shown on the dashboard)
```

This is the brief's `jawDeviation = abs(filteredSignal − baseline)` concept,
with an envelope so one sustained clench gives one smooth hump instead of
many zero-crossings.

## 4. The detector state machine (both channels)

```mermaid
stateDiagram-v2
  [*] --> IDLE
  IDLE --> CANDIDATE: activation ≥ threshold
  CANDIDATE --> IDLE: below release for releaseMs\n(RejectedShort, e.g. natural blink)
  CANDIDATE --> ACTIVE: held ≥ minActiveMs
  ACTIVE --> RELEASE: activation < release
  RELEASE --> ACTIVE: back ≥ release before releaseMs
  RELEASE --> COOLDOWN: below release for releaseMs\n→ EVENT (one NEXT/SELECT)
  ACTIVE --> ACTIVE: held > maxActiveMs → RejectedLong\n(no event on release)
  COOLDOWN --> IDLE: cooldownMs elapsed AND activation < release
```

Properties (all covered by `tests/host`):

* Exactly one event per qualifying hold, emitted on **release**. Holding forever
  never repeats the event.
* Hysteresis: dips between release and threshold do not end a hold. Dips below
  release shorter than `releaseMs` are ignored.
* Cooldown ends only once the signal is back below release, so the detector
  cannot re-trigger while the eye is still closed or the jaw still clenched.
* `millis()` wrap-around safe.

Firing on release (not on reaching `minActiveMs`) is what makes the maximum-hold
rejection possible. It adds `releaseMs` of latency after the user relaxes. While
a hold is valid, the OLED shows "RELEASE FOR NEXT" / "SELECTING..." so the user
knows when to let go.

## 5. Parameters, defaults and firmware limits

| Parameter | Default (start point) | Firmware limit | Notes |
|---|---|---|---|
| eyeThr | 300 counts | 1–4095 | Above baseline |
| eyeRel | 150 | 0 – < threshold | Hysteresis |
| eyePol | +1 | ±1 | |
| eyeMin | 600 ms | 20–5000 | Above typical natural-blink durations |
| eyeMax | 3000 ms | 0 (off) or > min, ≤ 20000 | |
| eyeRelMs | 60 ms | 0–1000 | |
| eyeCool | 800 ms | 0–10000 | |
| eyeSmooth | 15 ms | 0–500 | |
| eyeBase | 5000 ms | 200–60000 | |
| jawThr | 150 counts (envelope) | 1–4095 | Must be well above the noise floor |
| jawRel | 80 | 0 – < threshold | |
| jawMin | 300 ms | 20–5000 | |
| jawMax | 3000 ms | 0 or > min, ≤ 20000 | |
| jawRelMs | 100 ms | 0–1000 | |
| jawCool | 1500 ms | 0–10000 | Longer than a worst-case send (~1 s), so selections cannot queue up |
| jawEnv | 60 ms | 2–1000 | |
| jawBase | 1000 ms | 200–60000 | |

The limits are firmware sanity bounds (ADC range, timer sanity), **not**
physiological claims.

## 6. Calibration procedure (dashboard → Calibrate)

1. Fit the sensor or electrodes. On the Live tab, check the signal looks sane
   (jaw: leads "Connected", no saturation).
2. **Capture baseline** with the user at rest.
3. **Step 1 – rest (10 s):** relaxed, natural blinking. The firmware records
   activation min/max/mean/SD. Events are suppressed while recording.
4. **Step 2 – events (20 s):** 4–6 deliberate closures/clenches of about 1 s.
5. The dashboard suggests `rest = max(rest max, rest mean + 4·SD)` and
   `threshold = rest + 0.4·(peak − rest)`, `release = rest + 0.15·(peak − rest)`.
   If `peak < 1.5·rest + 10` it refuses and reports insufficient separation.
6. Apply, watch the Live tab, and do the false-trigger checks in
   [09-testing-procedures.md](09-testing-procedures.md) Stage 3. Then **Apply & save**.

Suggestions use the largest event's peak, so confirm that weaker events still
cross the threshold. Adjust the durations to the user's ability.
