# Seven-slide presentation outline

Slide 6 must use real measurements from `hardware/verification-log.md`. If a
number has not been measured, say "not yet measured". Do not estimate.

1. **Introduction and problem statement.** People with severe motor impairment
   (e.g. ALS, locked-in syndrome, spinal injury) may keep only eye and jaw
   movement. Many communication aids are costly or need hand or touch input.
   Goal: a low-cost, hands-free, offline phrase communicator.
2. **Proposed solution.** Intentional eye closure = NEXT, jaw clench = SELECT +
   SPEAK. Phrase list on an OLED, wireless speaker unit, caregiver phone for setup
   only. No internet, no router.
3. **System architecture.** Diagram from 02-architecture.md: Main ESP32 (sensors,
   detection, OLED, SoftAP, dashboard, NVS) ↔ NC1 UDP/ACK ↔ Speaker ESP32
   (validation, dedup, audio). Reliability: ACK-defined success, retries, heartbeats.
4. **Hardware and biological signal acquisition.** IR eye-blink sensor (eyelid
   reflectance), AD8232 ECG front end used experimentally for jaw activity:
   bandwidth limitation and motion artifact, presented honestly. Pin table, battery
   power and safety rules.
5. **Signal processing and calibration.** Baseline tracking, envelope, hysteresis +
   duration + cooldown state machine (diagram). Natural blink vs intentional
   closure by duration. Calibration assistant and dashboard screenshots.
6. **Working demonstration and measured results.** Live demo. Table of
   *measured* values: blink rejection rate, intentional detection rate, false
   selections per 10 min, link RTT min/avg/max, end-to-end success rate. Mark any
   unmeasured item "not yet measured".
7. **Future scope and conclusion.** Audio hardware (DFPlayer), dedicated EMG sensor
   if the AD8232 is insufficient, scanning keyboard, per-user profiles,
   enclosure, clinical-grade isolation, user trials with ethics approval.
