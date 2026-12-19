# 06 · Wireless architecture and NC1 protocol

## Network (zero-router)

* Main ESP32: Wi-Fi **SoftAP**, SSID `Assistive_Comm`, IP 192.168.4.1, channel 6,
  WPA2-PSK, max 4 clients. The password is **not** in the repository. The first-boot
  default comes from the git-ignored `src/secrets.h`. After that it can be changed
  from the dashboard and is stored in NVS.
* Speaker ESP32: **Station**, obtains its address by DHCP from the SoftAP.
  **No static IPs.** The speaker sends to its DHCP gateway (= the Main unit), and
  the Main unit learns the speaker's address from its heartbeats. This avoids
  address conflicts entirely.
* Phone: joins the same AP, opens http://192.168.4.1.
* Both ESP32s disable Wi-Fi modem sleep for steadier latency.

## Why UDP with application-level ACK instead of HTTP

| Criterion | HTTP (request to speaker) | UDP + ACK (chosen) |
|---|---|---|
| Blocking | The ESP32 `HTTPClient` blocks for connect and timeout (hundreds of ms+ when the speaker is gone) | `parsePacket()`/`endPacket()` return immediately |
| Latency | TCP handshake on every request | One datagram each way |
| Acknowledgement | HTTP response | Explicit ACK with status |
| Duplicate handling | Still needed for retries | Sequence numbers + boot IDs |
| Debuggability | Good | Good: ASCII messages, readable in serial logs |

The main design requirement is that the Main unit never freezes because the
speaker is offline. A non-blocking UDP exchange with bounded retries meets it
without a separate network task.

## Message format

One UDP datagram per message, port **47800** on both units, ASCII, maximum 159 bytes:

```
NC1|<TYPE>|<fields...>|<CRC16>
```

* `NC1`: protocol tag and version 1. Anything else is rejected.
* CRC: CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) over all bytes before the
  final `|`, as 4 upper-case hex digits. Wi-Fi already has a link-layer CRC. This
  one catches software and framing errors.
* Strict parsing: every numeric field must be fully numeric and in range.

| Type | Direction | Fields | Example |
|---|---|---|---|
| SEL | Main→Spk | mainBootId(hex8), seq, phraseId(1-based), audioTrack(1–255) | `NC1|SEL|1A2B3C4D|17|3|3|9F1E` |
| VOL | Main→Spk | mainBootId, seq, volume(0–30) | `NC1|VOL|1A2B3C4D|18|20|....` |
| PING | Main→Spk | mainBootId, seq | |
| ACK | Spk→Main | mainBootId (echo), seq (echo), status, detail | `NC1|ACK|1A2B3C4D|17|2|0|....` |
| HB | Spk→Main | speakerBootId, hbSeq, uptimeS, audioState, volume, rssi | every 1000 ms |

ACK status codes: 0 PLAYING, 1 DUPLICATE (detail = original status), 2 NO_AUDIO,
3 BAD_PHRASE, 4 AUDIO_ERROR, 5 OK, 6 INVALID.
Audio states (HB): 0 NONE, 1 READY, 2 PLAYING, 3 ERROR, 4 NO_MEDIA.

## Reliability rules

* **Retries:** a command is resent every 250 ms, up to 4 transmissions (about 1 s
  worst case), then reported as failed. Only one SEL can be in flight. A SELECT
  during sending is refused and shown as BUSY SENDING.
* **Duplicate prevention:** the speaker remembers the last 16 `seq` values for the
  current `mainBootId`. A repeat is **not replayed**. It is answered with
  `DUPLICATE` plus the original outcome, so a lost ACK followed by a retry never
  speaks the phrase twice. A new main boot ID (Main restarted, seq restarts at 1)
  clears the history.
* **Success is defined by the ACK.** The OLED shows SENT SUCCESSFULLY only for
  `PLAYING`. With the current no-audio speaker it shows **SENT - NO AUDIO**.
* **Link monitoring:** the speaker is online if a heartbeat arrived in the last
  3.5 s. Without any heartbeat ever, a SELECT fails at once ("speaker offline").
* **Speaker restart detection:** a change of speaker boot ID increments a counter.
* **Reconnection:** the speaker retries joining with exponential backoff
  (2 s up to 30 s) and reopens its UDP socket on reconnect.
* **Sender check:** the speaker only accepts commands whose source is its gateway
  (the Main unit).
* **Invalid messages** are counted (`bad` on the dashboard) and logged on the
  speaker's serial port.

## Security notes

WPA2-PSK protects the link. Anyone with the Wi-Fi password can open the dashboard
and send commands. That is acceptable for a supervised prototype. Change the
default password before any real use.
