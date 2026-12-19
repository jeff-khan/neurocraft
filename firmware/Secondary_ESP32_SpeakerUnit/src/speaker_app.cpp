// Speaker Unit application: Wi-Fi station, NC1 receiver, duplicate filter,
// audio dispatch, acknowledgements and heartbeats. Fully non-blocking loop.
#include "speaker_app.h"

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_random.h>

#include "audio_backend.h"
#include "shared/nc_protocol.h"
#include "speaker_config.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Missing src/secrets.h: copy src/secrets.example.h to src/secrets.h and set the Main unit's AP password."
#endif

namespace spk {
namespace {
WiFiUDP g_udp;
bool g_udpOpen = false;
uint32_t g_bootId = 0, g_hbSeq = 0;
uint32_t g_lastHb = 0, g_lastStatus = 0, g_lastAttempt = 0, g_backoff = timing::kReconnectBaseMs;
uint32_t g_ledFlashUntil = 0;
bool g_wasConnected = false;
nc::DuplicateFilter g_dups;
struct Counters { uint32_t rx, sel, dup, bad, foreign, acks, reconnects; } g_cnt = {};
uint16_t g_lastTrack = 0;
char g_serialLine[48];
size_t g_serialLen = 0;

void sendTo(IPAddress ip, const char* buf, size_t len) {
  if (!len) return;
  g_udp.beginPacket(ip, nc::kUdpPort);
  g_udp.write((const uint8_t*)buf, len);
  g_udp.endPacket();
}

void ack(IPAddress ip, uint32_t bootId, uint32_t seq, nc::AckStatus st, int32_t detail) {
  char out[nc::kMaxDatagram + 1];
  sendTo(ip, out, nc::buildAck(out, sizeof out, bootId, seq, st, detail));
  g_cnt.acks++;
}

void handle(char* buf, size_t len, IPAddress from) {
  g_cnt.rx++;
  // Only the Main unit (our DHCP gateway / SoftAP) may command the speaker.
  if (from != WiFi.gatewayIP()) { g_cnt.foreign++; return; }
  nc::Message m;
  nc::ParseError e = nc::parse(buf, len, m);
  if (e != nc::ParseError::None) {
    g_cnt.bad++;
    Serial.printf("[rx] rejected datagram: %s\n", nc::parseErrorName(e));
    return;
  }
  AudioBackend& audio = audioBackend();
  switch (m.type) {
    case nc::MsgType::Sel: {
      nc::SelMsg s;
      if (!nc::decodeSel(m, s)) {
        // Fields invalid: answer only if boot/seq are readable.
        uint32_t b, q;
        if (m.fieldCount >= 2 && nc::fieldHex32(m.fields[0], b) && nc::fieldU32(m.fields[1], q))
          ack(from, b, q, nc::AckStatus::BadPhrase, 0);
        g_cnt.bad++;
        return;
      }
      if (g_dups.seenBefore(s.bootId, s.seq)) {
        nc::AckStatus orig = nc::AckStatus::Ok;
        g_dups.resultFor(s.seq, orig);
        g_cnt.dup++;
        Serial.printf("[rx] duplicate SEL seq %lu - not replayed\n", (unsigned long)s.seq);
        ack(from, s.bootId, s.seq, nc::AckStatus::Duplicate, (int32_t)orig);
        return;
      }
      g_cnt.sel++;
      g_lastTrack = s.audioTrack;
      g_ledFlashUntil = millis() + 300;
      nc::AckStatus st = audio.play(s.audioTrack);
      g_dups.setResult(s.seq, st);
      Serial.printf("[rx] SEL seq %lu phrase %u track %u -> %s\n", (unsigned long)s.seq, s.phraseId, s.audioTrack,
                    nc::ackStatusName(st));
      ack(from, s.bootId, s.seq, st, audio.lastError());
      return;
    }
    case nc::MsgType::Vol: {
      nc::VolMsg v;
      if (!nc::decodeVol(m, v)) { g_cnt.bad++; return; }
      nc::AckStatus st = audio.setVolume(v.volume);
      Serial.printf("[rx] VOL %u -> %s\n", v.volume, nc::ackStatusName(st));
      ack(from, v.bootId, v.seq, st, v.volume);
      return;
    }
    case nc::MsgType::Ping: {
      nc::PingMsg p;
      if (!nc::decodePing(m, p)) { g_cnt.bad++; return; }
      ack(from, p.bootId, p.seq, nc::AckStatus::Ok, 0);
      return;
    }
    default:
      g_cnt.bad++;  // HB/ACK are never sent to the speaker
      return;
  }
}

void sendHeartbeat(uint32_t now) {
  char out[nc::kMaxDatagram + 1];
  AudioBackend& a = audioBackend();
  size_t n = nc::buildHb(out, sizeof out, g_bootId, ++g_hbSeq, now / 1000, (uint8_t)a.state(), a.volume(),
                         WiFi.RSSI());
  sendTo(WiFi.gatewayIP(), out, n);
}

void manageWifi(uint32_t now) {
  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !g_wasConnected) {
    Serial.printf("[wifi] connected: IP %s (DHCP), gateway %s, RSSI %d dBm\n", WiFi.localIP().toString().c_str(),
                  WiFi.gatewayIP().toString().c_str(), WiFi.RSSI());
    g_udpOpen = g_udp.begin(nc::kUdpPort);
    g_backoff = timing::kReconnectBaseMs;
    g_lastHb = 0;
  } else if (!connected && g_wasConnected) {
    Serial.println("[wifi] connection lost; reconnecting");
    g_udp.stop();
    g_udpOpen = false;
    g_lastAttempt = now;
  }
  g_wasConnected = connected;
  if (!connected && now - g_lastAttempt >= g_backoff) {
    g_lastAttempt = now;
    g_cnt.reconnects++;
    Serial.printf("[wifi] connecting to '%s' (next retry in %lu ms)\n", NC_AP_SSID, (unsigned long)g_backoff);
    WiFi.disconnect();
    WiFi.begin(NC_AP_SSID, NC_AP_PASSWORD);
    g_backoff = min(g_backoff * 2, timing::kReconnectMaxMs);
  }
}

void updateLed(uint32_t now) {
  bool on;
  if (now < g_ledFlashUntil) on = (now / 50) % 2;          // fast flicker: command received
  else if (g_wasConnected) on = true;                        // solid: linked
  else on = (now / 250) % 2;                                 // 2 Hz blink: searching
  digitalWrite(pins::kStatusLed, on ? HIGH : LOW);
}

void printStatus() {
  AudioBackend& a = audioBackend();
  Serial.printf("[status] up %lus wifi %s rssi %d | audio %s/%s vol %u err %ld | rx %lu sel %lu dup %lu bad %lu "
                "foreign %lu acks %lu reconnects %lu\n",
                (unsigned long)(millis() / 1000), g_wasConnected ? "OK" : "DOWN", g_wasConnected ? WiFi.RSSI() : 0,
                a.name(), nc::audioStateName((uint8_t)a.state()), a.volume(), (long)a.lastError(),
                (unsigned long)g_cnt.rx, (unsigned long)g_cnt.sel, (unsigned long)g_cnt.dup, (unsigned long)g_cnt.bad,
                (unsigned long)g_cnt.foreign, (unsigned long)g_cnt.acks, (unsigned long)g_cnt.reconnects);
}

void serialCommand(const char* c) {
  unsigned v;
  if (!strcmp(c, "status")) printStatus();
  else if (sscanf(c, "play %u", &v) == 1 && v >= 1 && v <= nc::kMaxAudioTrack)
    Serial.printf("[local] play %u -> %s\n", v, nc::ackStatusName(audioBackend().play((uint16_t)v)));
  else if (sscanf(c, "vol %u", &v) == 1 && v <= nc::kMaxVolume)
    Serial.printf("[local] vol %u -> %s\n", v, nc::ackStatusName(audioBackend().setVolume((uint8_t)v)));
  else if (*c) Serial.println("commands: status | play <1-255> | vol <0-30>");
}

void pollSerial() {
  while (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch == '\r') continue;
    if (ch == '\n') { g_serialLine[g_serialLen] = '\0'; serialCommand(g_serialLine); g_serialLen = 0; }
    else if (g_serialLen < sizeof g_serialLine - 1) g_serialLine[g_serialLen++] = ch;
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println();
  Serial.println("NeuroCraft Secondary ESP32 (Speaker Unit) starting");
  pinMode(pins::kStatusLed, OUTPUT);
  audioBackend().begin();
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(false);  // reconnection is handled explicitly with backoff
  g_bootId = esp_random();
  if (!g_bootId) g_bootId = 1;
  Serial.printf("[link] speaker boot id %08lX, UDP port %u\n", (unsigned long)g_bootId, nc::kUdpPort);
  g_lastAttempt = millis() - timing::kReconnectBaseMs;  // connect immediately
}

void loop() {
  const uint32_t now = millis();
  manageWifi(now);
  if (g_udpOpen) {
    char buf[nc::kMaxDatagram + 1];
    for (int guard = 0; guard < 8; guard++) {
      int size = g_udp.parsePacket();
      if (size <= 0) break;
      IPAddress from = g_udp.remoteIP();
      if ((size_t)size >= nc::kMaxDatagram) { g_udp.clear(); g_cnt.bad++; continue; }
      int n = g_udp.read((uint8_t*)buf, nc::kMaxDatagram);
      if (n > 0) handle(buf, (size_t)n, from);
    }
    if (now - g_lastHb >= timing::kHeartbeatMs) {
      g_lastHb = now;
      sendHeartbeat(now);
    }
  }
  audioBackend().update(now);
  updateLed(now);
  pollSerial();
  if (now - g_lastStatus >= timing::kStatusPrintMs) {
    g_lastStatus = now;
    printStatus();
  }
}

}  // namespace spk
