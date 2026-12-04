#!/usr/bin/env python3
"""Section-8 tables: i3 run 1 and run 2 vs Zen 5, per backend, with censoring for cells that hit the 60 s drain timeout.
Valid-item latency of an undecided item is counted as drain_end - arrival (lower bound) -> quantiles marked '>='.
usage: i3_final_tables.py <i3 r1 root> <i3 r2 root> <zen5 analysis dir>"""
import csv, json, math, sys
from pathlib import Path
R1, R2, Z5 = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
def pct(s, q): return s[min(len(s) - 1, max(0, math.ceil(len(s) * q) - 1))] if s else float("nan")
def summ(p):
    d = {}
    if (p / "summary.csv").is_file():
        for r in csv.DictReader(open(p / "summary.csv")): d[(r["backend"], r["cell"])] = r
    return d
def cens(cell):
    m = json.loads((cell / "meta.json").read_text()); de, se = m["drain_end_unix_ns"], m["send_end_unix_ns"]
    lat, und = [], 0
    with (cell / "items.csv").open() as f:
        for r in csv.DictReader(f):
            a, d, inv = int(r["arrival_ns"]), int(r["done_ns"]), r["invalid"] == "1"
            if d == 0: und += 1
            if not inv: lat.append((d if d else de) - a)
    lat.sort()
    rate = float("nan"); ext = float("nan")
    if und:
        q = [(int(r["t_ns"]), int(r["in_flight"])) for r in csv.DictReader(open(cell / "queue.csv"))]
        n40 = next((n for t, n in reversed(q) if t <= de - 20e9), float("nan"))
        rate = (n40 - und) / 20.0; ext = (de - se) / 1e9 + und / rate if rate > 0 else float("inf")
    return {"und": und, "p50": pct(lat, .5) / 1e6, "p95": pct(lat, .95) / 1e6, "p99": pct(lat, .99) / 1e6,
            "drain_ms": (de - se) / 1e6, "ext_s": ext}
def fm(x):
    if math.isnan(x): return "-"
    return f"{x:.2f}" if x < 10 else (f"{x:.1f}" if x < 100 else str(int(round(x))))
def fl(c):
    p = ">=" if c["und"] else ""
    return f"{p}{fm(c['p50'])}/{p}{fm(c['p95'])}/{p}{fm(c['p99'])}"
def fd(c):
    if c["und"]: return f"timeout ({c['und']} undecided; linear extrap. {c['ext_s']:.0f} s)"
    return fm(c["drain_ms"])
s1, s2, z = summ(R1 / "analysis"), summ(R2 / "analysis"), summ(Z5)
cells = sorted({k[1] for k in s1}, key=lambda c: (int(c.split("rate")[1]), float(c[1:].split("_")[0]), 0 if "random" in c else 1))
for be in ("blst", "opt"):
    print(f"\n#### {be}: valid-item latency, backlog (in-flight max), drain; i3 run 1 / i3 run 2 / Zen 5\n")
    print("| ratio | pos | rate/s | i3 r1 valid lat p50/p95/p99 ms | i3 r1 in-flight max | i3 r1 drain ms | i3 r2 valid lat p50/p95/p99 ms | i3 r2 in-flight max | i3 r2 drain ms | Zen 5 valid lat p50/p95/p99 ms | Zen 5 in-flight max | Zen 5 drain ms | backlog r1 / r2 / Zen 5 |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for c in cells:
        a = s1[(be, c)]; ratio, pos = a["ratio"], ("-" if float(a["ratio"]) == 0 else a["position"])
        c1 = cens(R1 / be / c)
        b = s2.get((be, c)); c2 = cens(R2 / be / c) if b else None
        zz = z.get((be, c))
        bl = lambda cc, r: "yes" if (cc["und"] or cc["drain_ms"] > 1000) else "no"
        zb = ("yes" if float(zz["drain_ms_after_send_end"]) > 1000 else "no") if zz else "n/a"
        r2s = f"{fl(c2)} | {int(float(b['inflight_max']))} | {fd(c2)}" if b else "n/a | n/a | n/a"
        print(f"| {ratio} | {pos} | {a['rate']} | {fl(c1)} | {int(float(a['inflight_max']))} | {fd(c1)} | {r2s} | "
              f"{fm(float(zz['lat_valid_p50_ms']))}/{fm(float(zz['lat_valid_p95_ms']))}/{fm(float(zz['lat_valid_p99_ms']))} | {int(float(zz['inflight_max']))} | {fm(float(zz['drain_ms_after_send_end']))} | "
              f"{bl(c1,a)} / {bl(c2,b) if b else 'n/a'} / {zb} |")
