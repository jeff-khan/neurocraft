# 04 · Electrical safety

NeuroCraft connects electrodes to a person. It is a **student/research prototype
and not a medical device**. These rules are mandatory for every test that involves
a human.

## Rules

1. **Battery power only while electrodes are attached.** The Main unit must run
   from a battery or USB power bank that is **not** plugged into a charger.
2. **No USB to a computer while electrodes are attached.** Laptops on a charger,
   desktop PCs and USB hubs can be earth-referenced or carry leakage from their
   mains supply. A laptop running on its own battery with the charger unplugged
   is still not considered isolated for this project unless a USB isolator rated
   for the purpose is used. Use the **Wi-Fi dashboard** to watch signals during
   human tests. That is one reason it exists.
3. **Serial Monitor / Serial Plotter sessions (Stage 2) use non-human signal
   sources** or a person with no electrodes attached (the eye-blink IR sensor has
   no skin contact). Jaw/AD8232 recordings on a person are done on battery, viewed
   over Wi-Fi.
4. **No mains-connected equipment anywhere in the circuit**: no bench supplies,
   oscilloscopes or signal generators connected while electrodes are on a person.
5. **Follow the AD8232 datasheet's patient-protection guidance.** The datasheet
   limits patient current to 10 µA and recommends series resistors on the inputs
   and the right-leg drive (supply voltage / 10 µA, e.g. > 330 kΩ for RLD at 3 V).
   Check whether your breakout already includes these resistors. The datasheet
   says the reference design is **not** a complete medically compliant system.
6. **Verify every voltage with a multimeter before connecting it to a GPIO**
   (eye-sensor output, DFPlayer TX). Use the divider in 03-wiring.md until measured.
7. **Skin care:** use fresh disposable gel electrodes, never on broken or irritated
   skin, and never place electrodes across the chest or head-to-limb such that
   current could pass across the heart. Jaw electrodes stay on one side of the face.
   Stop immediately if there is any discomfort, tingling or warmth.
8. **Never use NeuroCraft with someone who has an implanted electronic device**
   (pacemaker, defibrillator, neurostimulator) without that person's clinician's approval.
9. **Not for unsupervised use.** A caregiver must be present. The system must not
   be the user's only means of calling for help.

## Data handling

Biological signal recordings are personal health data. Do not commit recordings
to Git (`.gitignore` blocks common names under `recordings/`). Record only
summary statistics (baseline, noise, peak, pass/fail) in the verification log,
without names.
