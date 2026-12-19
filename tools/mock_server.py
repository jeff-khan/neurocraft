#!/usr/bin/env python3
"""Dashboard development server with SIMULATED data.

Serves dashboard/index.html and imitates the Main ESP32's HTTP API so the UI can
be developed and checked in a desktop/phone browser without hardware.
EVERYTHING THIS SERVER RETURNS IS SYNTHETIC. The telemetry carries "sim": true,
and the dashboard shows a "SIMULATED DATA" banner. Never use its output as
evidence of sensor behaviour.

Usage: python3 tools/mock_server.py [port]   then open http://localhost:8000
"""
import json
import math
import pathlib
import random
import sys
import time
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT = pathlib.Path(__file__).resolve().parent.parent
HTML = ROOT / "dashboard" / "index.html"
T0 = time.time()

cfg = {
    "eye": {"thr": 300, "rel": 150, "min": 600, "max": 3000, "relMs": 60, "cool": 800, "smooth": 15, "base": 5000,
            "adapt": True, "pol": 1, "en": True},
    "jaw": {"thr": 150, "rel": 80, "min": 300, "max": 3000, "relMs": 100, "cool": 1500, "base": 1000, "env": 60,
            "adapt": True, "en": True},
    "vol": 20,
    "phrases": [{"id": i + 1, "text": t, "track": i + 1} for i, t in enumerate(
        ["I need water", "I am hungry", "I feel uncomfortable", "Yes", "No", "Thanks"])],
}
state = {"seq": 0, "idx": 0, "dirty": False, "log": [], "cal": None, "calStats": None, "sent": 0}


def synth(t):
    """Synthetic waveforms: an eye 'closure' every 6 s and a jaw 'burst' every 9 s."""
    eye_closed = (t % 6) < 1.0
    eye = 600 + (900 if eye_closed else 0) + random.gauss(0, 8)
    jaw_amp = 250 if (t % 9) < 0.8 else 12
    jaw = 2048 + jaw_amp * math.sin(t * 2 * math.pi * 37) + random.gauss(0, 6)
    return eye, jaw, (900 if eye_closed else 0), abs(jaw_amp * 0.63)


def log(text):
    state["log"].insert(0, {"ms": int((time.time() - T0) * 1000), "t": text})
    del state["log"][12:]


class H(BaseHTTPRequestHandler):
    def _json(self, obj, code=200):
        body = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *a):
        pass

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        q = urllib.parse.parse_qs(u.query)
        if u.path == "/":
            body = HTML.read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "text/html")
            self.end_headers()
            self.wfile.write(body)
        elif u.path == "/api/config":
            self._json({**cfg, "report": "SIMULATED configuration", "dirty": state["dirty"],
                        "limits": {"maxPhrases": 16, "phraseLen": 40}, "ssid": "Assistive_Comm"})
        elif u.path == "/api/telemetry":
            now = time.time() - T0
            since = int(q.get("since", ["0"])[0])
            latest = int(now * 50)
            start = max(since + 1, latest - 63)
            h = {"seq": latest, "eyeF": [], "eyeB": [], "eyeA": [], "jawR": [], "jawE": []}
            for s in range(start, latest + 1):
                e, j, ea, je = synth(s / 50)
                h["eyeF"].append(round(e)); h["eyeB"].append(600); h["eyeA"].append(round(ea))
                h["jawR"].append(round(j)); h["jawE"].append(round(je))
            e, j, ea, je = synth(now)
            ph = cfg["phrases"]
            cal = state["calStats"] or {}
            self._json({
                "sim": True, "up": int(now), "heap": 180000, "rate": 500.0, "ovr": 0, "status": "SYSTEM READY (SIM)",
                "dirty": state["dirty"],
                "eye": {"en": True, "raw": round(e), "filt": e, "base": 600, "dev": e - 600, "act": ea,
                        "thr": cfg["eye"]["thr"], "rel": cfg["eye"]["rel"], "state": "ACTIVE" if ea else "IDLE",
                        "hold": 0, "sat": False, "flat": False, "events": 0, "rejected": 0},
                "jaw": {"en": True, "raw": round(j), "base": 2048, "dev": j - 2048, "env": je,
                        "thr": cfg["jaw"]["thr"], "rel": cfg["jaw"]["rel"], "state": "ACTIVE" if je > 100 else "IDLE",
                        "hold": 0, "loP": False, "loM": False, "sat": False, "noise": 7.5, "events": 0, "rejected": 0},
                "phrase": {"i": state["idx"], "n": len(ph), "text": ph[state["idx"] % len(ph)]["text"]},
                "spk": {"known": True, "online": True, "ip": "192.168.4.2", "age": 400, "rssi": -48, "audio": "NONE",
                        "vol": cfg["vol"], "up": int(now), "restarts": 0},
                "tx": {"state": "DELIVERED" if state["sent"] else "IDLE", "ack": "NO_AUDIO", "spoken": False,
                       "phrase": state["idx"], "seq": state["sent"], "rtt": 0, "rttMin": 0, "rttMax": 0, "rttAvg": 0,
                       "sent": state["sent"], "acked": 0, "failed": 0, "retries": 0, "bad": 0},
                "ap": {"clients": 2},
                "cal": {"active": state["cal"] is not None, "ch": (state["cal"] or "eye"), "n": cal.get("n", 0),
                        "dur": cal.get("dur", 0), "min": cal.get("min", 0), "max": cal.get("max", 0),
                        "mean": cal.get("mean", 0), "std": cal.get("std", 0), "fmean": 0, "fstd": 0, "events": 0},
                "hist": h, "log": state["log"],
            })
        else:
            self._json({"ok": False, "error": "Not found"}, 404)

    def do_POST(self):
        n = int(self.headers.get("Content-Length", 0))
        f = {k: v[0] for k, v in urllib.parse.parse_qs(self.rfile.read(n).decode()).items()}
        p = urllib.parse.urlparse(self.path).path
        if p == "/api/test":
            if f.get("event") == "next":
                state["idx"] = (state["idx"] + 1) % len(cfg["phrases"]); log("NEXT (sim dashboard)")
            else:
                state["sent"] += 1; log("SELECT (sim) -> ACK NO_AUDIO")
            return self._json({"ok": True, "message": "SIMULATED " + f.get("event", "")})
        if p == "/api/calibrate":
            a = f.get("action")
            if a == "start":
                state["cal"] = f.get("ch", "eye")
                state["calStats"] = None
            elif a == "stop":
                big = 900 if state["cal"] == "eye" else 157
                state["calStats"] = {"n": 5000, "dur": 10000, "min": 0, "max": random.choice([40, big]),
                                     "mean": 10, "std": 6}
                state["cal"] = None
            return self._json({"ok": True, "message": "SIMULATED calibration " + str(a)})
        if p == "/api/config":
            state["dirty"] = f.get("save") != "1"
            for k, v in f.items():
                for ch in ("eye", "jaw"):
                    if k.startswith(ch):
                        key = k[len(ch):]
                        key = key[0].lower() + key[1:] if key else key
                        if key in cfg[ch]:
                            cfg[ch][key] = float(v) if key not in ("en", "adapt") else v == "1"
            return self._json({"ok": True, "message": "SIMULATED apply"})
        if p == "/api/phrases":
            c = int(f["count"])
            cfg["phrases"] = [{"id": i + 1, "text": f[f"p{i}"], "track": int(f[f"t{i}"])} for i in range(c)]
            state["idx"] %= c
            return self._json({"ok": True, "message": "SIMULATED phrases saved"})
        return self._json({"ok": True, "message": "SIMULATED " + p})


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8000
    print(f"SIMULATED NeuroCraft API on http://localhost:{port} (synthetic data only)")
    ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
