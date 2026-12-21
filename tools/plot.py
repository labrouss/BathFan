#!/usr/bin/env python3
"""Plot a BathFan CSV log:  humidity, baseline, temperature and fan duty, with shower runs shaded.

    pip install matplotlib
    python tools/plot.py bathfan-2026-12-21.csv                  # opens a window
    python tools/plot.py bathfan-2026-12-21.csv -o shower.png    # saves a PNG
    python tools/plot.py bathfan-*.csv --from "2026-12-21 07:00" --to "2026-12-21 09:00"
"""
import argparse
import csv
import glob
from datetime import datetime


def load(paths):
    rows = []
    for p in paths:
        with open(p, encoding="utf-8") as f:
            for r in csv.DictReader(f):
                try:
                    r["dt"] = datetime.strptime(r["time"], "%Y-%m-%d %H:%M:%S")
                    rows.append(r)
                except (KeyError, ValueError):
                    pass
    rows.sort(key=lambda r: r["dt"])
    return rows


def num(v):
    try:
        return float(v)
    except (TypeError, ValueError):
        return float("nan")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv", nargs="+", help="CSV file(s) from tools/logger.py (wildcards ok)")
    ap.add_argument("-o", "--output", help="save to this image instead of showing a window")
    ap.add_argument("--from", dest="t_from", help='start time, e.g. "2026-12-21 07:00"')
    ap.add_argument("--to", dest="t_to", help="end time")
    a = ap.parse_args()

    import matplotlib
    if a.output:
        matplotlib.use("Agg")
    import matplotlib.dates as mdates
    import matplotlib.pyplot as plt

    paths = [p for pat in a.csv for p in (glob.glob(pat) or [pat])]
    rows = load(paths)
    if a.t_from:
        rows = [r for r in rows if r["dt"] >= datetime.fromisoformat(a.t_from)]
    if a.t_to:
        rows = [r for r in rows if r["dt"] <= datetime.fromisoformat(a.t_to)]
    if not rows:
        raise SystemExit("no rows in that range")

    t = [r["dt"] for r in rows]
    fig, ax = plt.subplots(figsize=(13, 5.5))
    ax.plot(t, [num(r["rh"]) for r in rows], color="#1f77b4", lw=1.8, label="Humidity %")
    ax.plot(t, [num(r["baseline"]) for r in rows], color="#888", lw=1.2, ls="--", label="Baseline %")
    ax.fill_between(t, 0, [num(r["fan_duty"]) for r in rows], color="#ff9f43", alpha=0.3, step="post", label="Fan duty %")

    # shade running / overrun periods
    start = None
    for r in rows + [{"dt": t[-1], "state": "idle"}]:
        active = r["state"] in ("running", "overrun")
        if active and start is None:
            start = r["dt"]
        elif not active and start is not None:
            ax.axvspan(start, r["dt"], color="#4aa3ff", alpha=0.08)
            start = None

    ax.set_ylim(0, 100)
    ax.set_ylabel("% RH / % duty")
    ax.grid(alpha=0.3)
    ax2 = ax.twinx()
    ax2.plot(t, [num(r["temp_c"]) for r in rows], color="#d62728", lw=1.2, alpha=0.8, label="Temperature °C")
    ax2.set_ylabel("°C")
    ax.xaxis.set_major_formatter(mdates.DateFormatter("%d/%m %H:%M"))
    fig.autofmt_xdate()
    h1, l1 = ax.get_legend_handles_labels()
    h2, l2 = ax2.get_legend_handles_labels()
    ax.legend(h1 + h2, l1 + l2, loc="upper left", frameon=False, ncol=4)
    rh = [num(r["rh"]) for r in rows]
    rh = [v for v in rh if v == v]
    ax.set_title(f"BathFan  {t[0]:%d/%m %H:%M} – {t[-1]:%d/%m %H:%M}   ·   RH min {min(rh):.0f} %, max {max(rh):.0f} %")
    fig.tight_layout()
    if a.output:
        fig.savefig(a.output, dpi=130)
        print("saved", a.output)
    else:
        plt.show()


if __name__ == "__main__":
    main()
