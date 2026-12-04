#!/usr/bin/env python3
"""Render the i3 (2026-11-08) REPORT tables: i3 matrix per backend side by side with Zen 5, per-item fallback cost.
usage: i3_report_tables.py <i3 analysis dir> <zen5 analysis dir> <i3 matrix root (raw traces)>"""
import csv, json, math, statistics, sys
from pathlib import Path
I3, Z5, RAW = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
def rows(p):
    d = {}
    for r in csv.DictReader(open(p / "summary.csv")):
        d[(r["backend"], r["ratio"], r["position"], r["rate"])] = r
    return d
i3, z5 = rows(I3), rows(Z5)
def v(x): return float(x) if x not in ("", None) else float("nan")
def f(x, kind="ms"):
    x = v(x)
    if math.isnan(x): return "-"
    if kind == "int": return str(int(round(x)))
    if kind == "rate": return str(int(round(x))) if x < 1e4 else f"{x:.1e}".replace("e+0", "e")
    if x < 10: return f"{x:.2f}"
    if x < 100: return f"{x:.1f}"
    return str(int(round(x)))
def f1(x):
    x = v(x)
    if math.isnan(x): return "-"
    return f"{x:.1f}" if x < 100 else str(int(round(x)))
order = sorted({k[1:] for k in i3}, key=lambda k: (float(k[2]), float(k[0]), 0 if k[1] == "random" else 1))
backends = [b for b in ("blst", "opt") if any(k[0] == b for k in i3)]
pos = lambda k: "-" if float(k[0]) == 0 else k[1]
bl = lambda r: "yes" if v(r["drain_ms_after_send_end"]) > 1000 else "no"

for be in backends:
    print(f"\n#### {be}: full i3 rows (same columns as the 2.5 / 7.1 tables)\n")
    print("| ratio | pos | rate/s | items | batches | failed | req p50 | agg p50 | valid batch p50 ms | reject p50/p99 ms | diag wall p50/p99 ms | diag cpu p50 ms | valid lat p50/p95/p99 ms | polluted-valid p50/p99 | inflight p50/p99/max | drain ms | fallback ms/s | limit flushes | verifier busy |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for k in order:
        r = i3[(be,) + k]; nf = r["batches_failed"] == "0"
        print(f"| {k[0]} | {pos(k)} | {k[2]} | {r['items']} | {r['batches']} | {r['batches_failed']} | {r['requests_p50']} | {r['after_agg_p50']} | "
              f"{f(r['batch_dur_valid_p50_ms'])} | {'-' if nf else f(r['batch_dur_failed_p50_ms'])+'/'+f(r['batch_dur_failed_p99_ms'])} | "
              f"{'-' if nf else f(r['diag_wall_p50_ms'])+'/'+f(r['diag_wall_p99_ms'])} | {'-' if nf else f1(r['diag_cpu_p50_ms'])} | "
              f"{f(r['lat_valid_p50_ms'])}/{f(r['lat_valid_p95_ms'])}/{f(r['lat_valid_p99_ms'])} | "
              f"{'-' if nf else f1(r['lat_valid_polluted_p50_ms'])+'/'+f1(r['lat_valid_polluted_p99_ms'])} | "
              f"{f(r['inflight_p50'],'int')}/{f(r['inflight_p99'],'int')}/{f(r['inflight_max'],'int')} | {f(r['drain_ms_after_send_end'],'int')} | "
              f"{f(r['fallback_cpu_ms_per_s'],'rate')} | {r['flush_limit']} | {v(r['verifier_busy_frac']):.2f} |")

for be in backends:
    print(f"\n#### {be}: i3 vs Zen 5 (valid-item latency, backlog, drain)\n")
    print("| ratio | pos | rate/s | i3 valid lat p50/p95/p99 ms | Zen 5 valid lat p50/p95/p99 ms | i3 inflight p99/max | Zen 5 inflight p99/max | i3 drain ms | Zen 5 drain ms | backlog (drain > 1 s) i3 / Zen 5 |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    for k in order:
        a, b = i3[(be,) + k], z5.get((be,) + k)
        zl = f"{f(b['lat_valid_p50_ms'])}/{f(b['lat_valid_p95_ms'])}/{f(b['lat_valid_p99_ms'])}" if b else "n/a"
        print(f"| {k[0]} | {pos(k)} | {k[2]} | {f(a['lat_valid_p50_ms'])}/{f(a['lat_valid_p95_ms'])}/{f(a['lat_valid_p99_ms'])} | {zl} | "
              f"{f(a['inflight_p99'],'int')}/{f(a['inflight_max'],'int')} | {f(b['inflight_p99'],'int')+'/'+f(b['inflight_max'],'int') if b else 'n/a'} | "
              f"{f(a['drain_ms_after_send_end'],'int')} | {f(b['drain_ms_after_send_end'],'int') if b else 'n/a'} | {bl(a)} / {bl(b) if b else 'n/a'} |")

def per_item_from_batches(cells_dir, be, cell):
    p = cells_dir / "cells" / be / cell / "batches.csv"
    if not p.is_file(): return float("nan"), 0
    xs = []
    for r in csv.DictReader(open(p)):
        if r["outcome"] != "valid" and r.get("fallbacks") not in ("", None, "0"):
            xs.append(float(r["diag_cpu_ms"]) / int(r["fallbacks"]))
    return (statistics.median(xs) if xs else float("nan")), len(xs)
def fallback_events(be, cell):
    p = RAW / be / cell / "trace.jsonl"; xs = []
    if not p.is_file(): return []
    with p.open() as fh:
        for line in fh:
            if '"gossip_fallback"' in line:
                e = json.loads(line); xs.append(e.get("duration_ns", 0) / 1e6)
    return sorted(xs)
def q(xs, p):
    if not xs: return float("nan")
    return xs[min(len(xs) - 1, max(0, math.ceil(len(xs) * p) - 1))]

print("\n#### Per-item fallback cost (cells with failed batches and no backlog)\n")
print("| backend | ratio | pos | rate/s | i3 fallback events | i3 single-item fallback Verify p50/p95 ms (trace) | i3 per-item = diag cpu / fallbacks, median over failed batches ms | Zen 5 same ms | i3 diag cpu p50 per failed batch ms | Zen 5 same | i3 diag wall p50 ms | Zen 5 same | i3 reject p50 ms | Zen 5 same | i3 valid batch p50 ms | Zen 5 same |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
for be in backends:
    for k in order:
        a, b = i3[(be,) + k], z5.get((be,) + k)
        if a["batches_failed"] == "0" or bl(a) == "yes": continue
        ev = fallback_events(be, a["cell"])
        pi_i3, _ = per_item_from_batches(I3, be, a["cell"]); pi_z5, _ = per_item_from_batches(Z5, be, a["cell"])
        zz = lambda key: f(b[key]) if b else "n/a"
        print(f"| {be} | {k[0]} | {k[1]} | {k[2]} | {len(ev)} | {f(q(ev,0.5))}/{f(q(ev,0.95))} | {f(pi_i3)} | {f(pi_z5)} | {f1(a['diag_cpu_p50_ms'])} | {f1(b['diag_cpu_p50_ms']) if b else 'n/a'} | "
              f"{f(a['diag_wall_p50_ms'])} | {zz('diag_wall_p50_ms')} | {f(a['batch_dur_failed_p50_ms'])} | {zz('batch_dur_failed_p50_ms')} | {f(a['batch_dur_valid_p50_ms'])} | {zz('batch_dur_valid_p50_ms')} |")

print("\n#### Diagnostics (i3)\n")
for be in backends:
    for k in order:
        r = i3[(be,) + k]
        print(f"{be} {r['cell']} pass={r['test_pass']} inv_acc={r['invalid_accepted']} val_rej={r['valid_rejected']} unassigned={r['items_unassigned']} "
              f"req-items={r['requests_minus_items']} disagree={v(r['assign_time_vs_seq_disagree']):.3f} failed_wo_invalid={r['failed_batches_without_invalid_item']} "
              f"limit={r['flush_limit']} busy={v(r['verifier_busy_frac']):.3f} fb_unattr={r['fallbacks_unattributed']} classes={r['failed_error_classes']} host={r['host']} gomaxprocs={r['gomaxprocs']} eff_rate={f(r['effective_rate'])}")
