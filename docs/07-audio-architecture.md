# 07 · Audio architecture

**Current status (2026-12-19): no audio hardware has been acquired.** The speaker
firmware runs the `NONE` backend. It receives, validates and acknowledges
selections with `NO_AUDIO`, and nothing is spoken. Nobody should rely on spoken
output until a backend is installed and Stage 5 has passed.

## Options compared

Ratings are qualitative engineering judgements. Prices and availability vary by
supplier, so check locally.

| Criterion | A: DFPlayer Mini + microSD + speaker | B: MAX98357A I²S amp + speaker | C: PAM8403 + speaker |
|---|---|---|---|
| Availability | Very common | Common | Very common |
| Audio quality | Good for speech (MP3 decoded on module, built-in ~3 W amp per wiki) | Good (digital I²S, class-D) | Depends on source |
| Implementation complexity | Low: UART commands, files on SD | Medium–high: storage (LittleFS/SD), WAV/MP3 decoding on the ESP32, I²S driver, timing | **Not a complete solution**: an amplifier only, it needs an analog audio source |
| Reliability | Independent playback hardware, ESP32 timing not involved. Known quirk: file indexing, avoided by using `/mp3/NNNN.mp3` + `playMp3Folder` | Decoding competes with Wi-Fi for CPU/RAM | n/a |
| Power | 5 V, speaker-dependent | 5 V, speaker-dependent | 5 V |
| Offline | Yes | Yes | n/a |
| Phrase updates | Copy new MP3 to the card | Re-flash or re-upload filesystem | n/a |

**Recommendation: Option A (DFPlayer Mini).** It is the simplest path to reliable,
offline, pre-recorded phrases and keeps audio work off the ESP32. Option C alone
cannot produce speech. Option B is a later upgrade if better integration is wanted.

## What is implemented

* `AudioBackend` interface (`src/audio_backend.h`): `begin`, `update`, `play(track)`,
  `setVolume`, `state`, `volume`, `lastError`.
* `audio_none.cpp`: **default**, honest no-audio backend.
* `audio_dfplayer.cpp`: DFPlayer backend. It **compiles** (checked with
  DFRobotDFPlayerMini 1.0.6) but is **not hardware-tested**. It is enabled with
  `NC_AUDIO_BACKEND NC_AUDIO_DFPLAYER` in `speaker_config.h`. It handles: no
  module or no card (`NO_MEDIA`, ACK `AUDIO_ERROR`), card removed, error codes
  such as file mismatch (reported in HB as `ERROR`), volume 0–30, optional BUSY pin.
  Limitation: the DFPlayer reports a missing file *after* the play command, so ACK
  `PLAYING` means "command accepted". A later error is visible as audio state ERROR.

## Audio file convention (DFPlayer)

```
microSD (FAT32)
└── mp3/
    ├── 0001.mp3   "I need water"
    ├── 0002.mp3   "I am hungry"
    ├── 0003.mp3   "I feel uncomfortable"
    ├── 0004.mp3   "Yes"
    ├── 0005.mp3   "No"
    └── 0006.mp3   "Thanks"
```

Each phrase in the dashboard has a **track number** (1–255) that selects
`/mp3/NNNN.mp3`. Editing a phrase's *text* does not change its recording. Record
a new file and set the track number to match. Recordings can be the user's or a
family member's voice, or offline TTS generated on a PC.

## Enabling the DFPlayer later (checklist)

1. Buy a DFPlayer Mini, a microSD (≤ 32 GB, FAT32) and a 4–8 Ω speaker (< 3 W).
2. Wire per [03-wiring.md](03-wiring.md#planned-dfplayer-mini-wiring-only-after-the-module-is-acquired). Measure DFPlayer TX ≤ 3.3 V.
3. Install the **DFRobotDFPlayerMini** library.
4. Set `NC_AUDIO_BACKEND NC_AUDIO_DFPLAYER`, build and flash.
5. Run Stage 5 tests and record the results in the verification log.
