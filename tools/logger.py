#!/usr/bin/env python3
"""Log BathFan readings to CSV (standard library only).

    python tools/logger.py                                  # bathfan.local, every 10 s -> bathfan-YYYY-MM-DD.csv
    python tools/logger.py --host 192.168.10.30 --interval 5
    python tools/logger.py --backfill                       # first write the device's last 24 h (1-min samples)
    python tools/logger.py --out showers.csv                # one file instead of one per day

Runs until Ctrl+C. Survives Wi-Fi drops and device reboots (logs the gap, keeps polling).
Shower events from /api/events are appended to bathfan-events.csv as they appear.
Plot afterwards with:  python tools/plot.py bathfan-2026-12-21.csv
"""
import argparse
import csv
import json
import os
import sys
import time
import urllib.request
from datetime import datetime

FIELDS = ["time", "epoch", "rh", "temp_c", "dew_c", "baseline", "excess", "mode", "state",
          "fan_duty", "fan_rpm", "fan_on", "fan_fault", "sensor", "sensor_ok", "rssi", "uptime_s", "reset_reason"]
EVENT_FIELDS = ["start", "start_epoch", "duration_s", "baseline", "peak", "clear_after_peak_s", "trigger", "end"]
STATES = ["idle", "running", "overrun", "cooldown", "manual", "fault"]
TRIG = {"r": "rise", "a": "absolute"}
END = {"n": "normal", "p": "plateau", "m": "max runtime", "u": "manual override", "s": "sensor fault"}


def get(base, path, timeout):
    with urllib.request.urlopen(base + path, timeout=timeout) as r:
        return json.loads(r.read().decode())


def iso(epoch):
    return datetime.fromtimestamp(epoch).strftime("%Y-%m-%d %H:%M:%S")


class Sink:
    """CSV writer that rolls over to a new file each day (unless --out is given)."""

    def __init__(self, out, fields, prefix):
        self.fixed, self.fields, self.prefix = out, fields, prefix
        self.path = self.fh = self.w = None

    def _open(self, epoch):
        path = self.fixed or f"{self.prefix}-{datetime.fromtimestamp(epoch):%Y-%m-%d}.csv"
        if path == self.path:
            return
        if self.fh:
            self.fh.close()
        new = not os.path.exists(path) or os.path.getsize(path) == 0
        self.fh = open(path, "a", newline="", encoding="utf-8")
        self.w = csv.DictWriter(self.fh, fieldnames=self.fields, extrasaction="ignore")
        if new:
            self.w.writeheader()
        self.path = path
        print(f"-> writing {path}")

    def write(self, row, epoch):
        self._open(epoch)
        self.w.writerow(row)
        self.fh.flush()


def status_row(s):
    sen, fan = s.get("sensor", {}), s.get("fan", {})
    epoch = s.get("time") or int(time.time())          # device time if NTP-synced, else PC time
    return epoch, {
        "time": iso(epoch), "epoch": epoch,
        "rh": sen.get("rh", ""), "temp_c": sen.get("t", ""), "dew_c": sen.get("dew", ""),
        "baseline": s.get("baseline") if s.get("baseline") is not None else "",
        "excess": s.get("excess") if s.get("excess") is not None else "",
        "mode": s.get("mode", ""), "state": s.get("state", ""),
        "fan_duty": fan.get("duty", ""), "fan_rpm": fan.get("rpm", ""),
        "fan_on": int(bool(fan.get("powered"))), "fan_fault": int(bool(fan.get("fault"))),
        "sensor": sen.get("type", ""), "sensor_ok": int(bool(sen.get("ok"))),
        "rssi": s.get("rssi", ""), "uptime_s": s.get("uptime", ""), "reset_reason": s.get("resetReason", ""),
    }


def backfill(base, sink, timeout):
    h = get(base, "/api/history", timeout)
    data, step, end = h.get("data", []), h.get("interval", 60), h.get("end") or int(time.time())
    print(f"Backfilling {len(data)} samples ({len(data) * step // 60} min) from the device")
    for i, r in enumerate(data):
        epoch = end - (len(data) - 1 - i) * step
        rh, t, duty, rpm, base_, st = r
        sink.write({"time": iso(epoch), "epoch": epoch, "rh": rh if rh else "", "temp_c": t if rh else "",
                    "baseline": base_ or "", "excess": round(rh - base_, 1) if rh and base_ else "",
                    "state": STATES[st] if st < len(STATES) else st, "fan_duty": duty, "fan_rpm": rpm,
                    "fan_on": int(duty > 0), "sensor_ok": int(bool(rh)), "mode": "(history)"}, epoch)


def sync_events(base, sink, seen, timeout):
    for e in reversed(get(base, "/api/events", timeout).get("events", [])):    # oldest first
        key = (e["start"], e["duration"], e["peak"])
        if key in seen:
            continue
        seen.add(key)
        ep = e["start"] or int(time.time())
        sink.write({"start": iso(ep) if e["start"] else "(time not synced)", "start_epoch": e["start"],
                    "duration_s": e["duration"], "baseline": e["baseline"], "peak": e["peak"],
                    "clear_after_peak_s": e["clear"], "trigger": TRIG.get(e["trigger"], e["trigger"]),
                    "end": END.get(e["end"], e["end"])}, ep)
        print(f"   event: {iso(ep)}  {e['baseline']} -> {e['peak']} %  {e['duration'] // 60} min")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--host", default="bathfan.local", help="device hostname or IP (default bathfan.local)")
    ap.add_argument("--interval", type=float, default=10, help="seconds between samples (default 10, min 2)")
    ap.add_argument("--out", help="single CSV file (default: one file per day)")
    ap.add_argument("--prefix", default="bathfan", help="file prefix for daily files (default bathfan)")
    ap.add_argument("--backfill", action="store_true", help="first write the device's stored 24 h history")
    ap.add_argument("--timeout", type=float, default=5)
    a = ap.parse_args()
    base = a.host if a.host.startswith("http") else "http://" + a.host
    interval = max(2.0, a.interval)                    # the sensor only updates every 2 s

    sink = Sink(a.out, FIELDS, a.prefix)
    events = Sink(None, EVENT_FIELDS, a.prefix + "-events")
    events.fixed = f"{a.prefix}-events.csv"
    seen = set()
    if os.path.exists(events.fixed):                   # don't duplicate events across restarts
        with open(events.fixed, encoding="utf-8") as f:
            for r in csv.DictReader(f):
                try:
                    seen.add((int(r["start_epoch"]), int(r["duration_s"]), float(r["peak"])))
                except (KeyError, ValueError):
                    pass

    print(f"Logging {base} every {interval:g} s — Ctrl+C to stop")
    if a.backfill:
        try:
            backfill(base, sink, a.timeout)
        except Exception as e:  # noqa: BLE001
            print(f"backfill failed: {e}")

    down_since, n, last_ev, last_up = None, 0, 0, None
    while True:
        t0 = time.time()
        try:
            epoch, row = status_row(get(base, "/api/status", a.timeout))
            sink.write(row, epoch)
            n += 1
            if down_since:
                print(f"{iso(time.time())}  device back after {int(time.time() - down_since)} s")
                down_since = None
            up = row["uptime_s"]
            if isinstance(up, int) and last_up is not None and up < last_up:
                print(f"{row['time']}  ⚠ device REBOOTED (uptime {last_up} -> {up} s, reason: {row['reset_reason']})")
            last_up = up if isinstance(up, int) else last_up
            if n % 30 == 1:
                print(f"{row['time']}  RH {row['rh']}%  T {row['temp_c']}°C  base {row['baseline']}  "
                      f"{row['state']}  fan {row['fan_duty']}%   ({n} rows)")
            if time.time() - last_ev > 60:
                sync_events(base, events, seen, a.timeout)
                last_ev = time.time()
        except KeyboardInterrupt:
            raise
        except Exception as e:  # noqa: BLE001
            if not down_since:
                down_since = time.time()
                print(f"{iso(time.time())}  device unreachable ({e.__class__.__name__}: {e}) — retrying")
        time.sleep(max(0.0, interval - (time.time() - t0)))


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nstopped")
        sys.exit(0)
