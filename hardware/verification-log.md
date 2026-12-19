# Hardware verification log

Record **measured** results only. Date every entry and name who measured. Leave
`PENDING` until the item is actually tested. No personal or identifying data
about test participants, and no raw biological recordings, belong in this file.

Procedures: [docs/09-testing-procedures.md](../docs/09-testing-procedures.md).

## Summary (as of 2026-12-19)

**No hardware tests have been performed.** All firmware has only been compiled
and its logic unit-tested on a PC (see docs/software-test-report.md).

## Stage 1 – Hardware verification

| ID | Item | Result | Date / by |
|---|---|---|---|
| 1.1 | Main board model / module marking | PENDING | |
| 1.1b | Speaker board model | PENDING | |
| 1.2 | Eye sensor exact model, pin labels, analog output present? | PENDING | |
| 1.3 | Eye sensor documented supply voltage | PENDING | |
| 1.4 | Eye sensor OUT voltage (eye open / closed) | PENDING | |
| 1.5 | GPIO35 voltage via divider, OUT high | PENDING | |
| 1.6 | AD8232 supply voltage at module | PENDING | |
| 1.7 | AD8232 LO+/LO− with leads off; SDN handling | PENDING | |
| 1.8 | OLED I²C address (boot scan) / controller | PENDING | |
| 1.9 | Current draw Main / Speaker | PENDING | |
| 1.10 | Audio hardware | None acquired (owner, 2026-12-19) | |

## Stage 2 – Sensor acquisition

| ID | Measurement | Result | Date / by |
|---|---|---|---|
| 2.1 | Eye baseline / noise | PENDING | |
| 2.2 | Natural blink peak / duration | PENDING | |
| 2.3 | Deliberate closure peak / duration | PENDING | |
| 2.4 | Jaw relaxed baseline / noise floor | PENDING | |
| 2.5 | Jaw clench envelope peak | PENDING | |
| 2.6 | Jaw disturbances (talk, swallow, head turn, chew) | PENDING | |
| 2.7 | Repeatability after re-fit | PENDING | |
| — | AD8232 suitability decision | PENDING | |

## Stage 3 – Signal processing

| ID | Test | Result | Date / by |
|---|---|---|---|
| 3.1 | Calibration suggestion eye / jaw | PENDING | |
| 3.2 | Natural blinks rejected (n/20) | PENDING | |
| 3.3 | Deliberate closures detected (n/20) | PENDING | |
| 3.4 | 5 s closure ignored | PENDING | |
| 3.5 | One event per hold | PENDING | |
| 3.6 | Clenches detected (n/20) | PENDING | |
| 3.7 | False events in 5 min activity | PENDING | |
| 3.8 | Leads-off blocks SELECT | PENDING | |
| 3.9 | 15 min drift | PENDING | |

## Stages 4–8

| ID | Test | Result | Date / by |
|---|---|---|---|
| 4.x | OLED layout / messages / headless operation | PENDING | |
| 5.x | Speaker unit alone (NONE backend log) | PENDING | |
| 6.1 | Speaker joins AP (DHCP) | PENDING | |
| 6.2 | 20 SELECTs, RTT min/avg/max | PENDING | |
| 6.3 | Duplicate protection observed | PENDING | |
| 6.4 | Speaker restart recovery | PENDING | |
| 6.5 | Main restart recovery | PENDING | |
| 6.6 | Speaker off: Main stays responsive | PENDING | |
| 6.7 | Range / RSSI | PENDING | |
| 7.x | Dashboard on phone (load, live, apply, save, persist) | PENDING | |
| 8.x | Full integration success rate / false selections | PENDING | |
