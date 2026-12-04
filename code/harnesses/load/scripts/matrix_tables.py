#!/usr/bin/env python3
"""Render the REPORT.md tables for the Zen 5 pollution matrix from analysis/summary.csv (both backends)."""
import csv, math, sys
rows = list(csv.DictReader(open(sys.argv[1])))
def f(x, kind="ms"):
    v = float(x)
    if math.isnan(v): return "-"
    if kind == "int": return str(int(round(v)))
    if kind == "rate":
        return str(int(round(v))) if v < 1e4 else f"{v:.1e}".replace("e+0", "e")
    if v < 10: return f"{v:.2f}"
    if v < 100: return f"{v:.1f}"
    return str(int(round(v)))
def f1(x):
    v = float(x)
    if math.isnan(v): return "-"
    return f"{v:.1f}" if v < 100 else str(int(round(v)))
key = lambda r: (float(r["rate"]), float(r["ratio"]), 0 if r["position"] == "random" else 1)
by = {}
for r in rows: by.setdefault(r["backend"], []).append(r)
for be in sorted(by): by[be].sort(key=key)
print("### opt rows (same columns as the blst table)\n")
print("| ratio | pos | rate/s | items | batches | failed | req p50 | agg p50 | valid batch p50 ms | reject p50/p99 ms | diag wall p50/p99 ms | diag cpu p50 ms | valid lat p50/p95/p99 ms | polluted-valid p50/p99 | inflight p50/p99/max | drain ms | fallback ms/s |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
for r in by["opt"]:
    pos = "-" if float(r["ratio"]) == 0 else r["position"]
    rej = "-" if r["batches_failed"] == "0" else f"{f(r['batch_dur_failed_p50_ms'])}/{f(r['batch_dur_failed_p99_ms'])}"
    dw = "-" if r["batches_failed"] == "0" else f"{f(r['diag_wall_p50_ms'])}/{f(r['diag_wall_p99_ms'])}"
    dc = "-" if r["batches_failed"] == "0" else f1(r["diag_cpu_p50_ms"])
    pv = "-" if r["batches_failed"] == "0" else f"{f1(r['lat_valid_polluted_p50_ms'])}/{f1(r['lat_valid_polluted_p99_ms'])}"
    print(f"| {r['ratio']} | {pos} | {r['rate']} | {r['items']} | {r['batches']} | {r['batches_failed']} | {r['requests_p50']} | {r['after_agg_p50']} | "
          f"{f(r['batch_dur_valid_p50_ms'])} | {rej} | {dw} | {dc} | {f(r['lat_valid_p50_ms'])}/{f(r['lat_valid_p95_ms'])}/{f(r['lat_valid_p99_ms'])} | {pv} | "
          f"{f(r['inflight_p50'],'int')}/{f(r['inflight_p99'],'int')}/{f(r['inflight_max'],'int')} | {f(r['drain_ms_after_send_end'],'int')} | {f(r['fallback_cpu_ms_per_s'],'rate')} |")
print("\n### side by side (blst | opt), same cells\n")
print("| ratio | pos | rate/s | failed batches | diag cpu p50 ms | fallback ms/s | valid lat p50 ms | valid lat p99 ms | inflight max | drain ms | backlog (drain > 1 s) |")
print("|---|---|---|---|---|---|---|---|---|---|---|")
bl = {(r["ratio"], r["position"], r["rate"]): r for r in by["blst"]}
for a in by["opt"]:
    b = bl[(a["ratio"], a["position"], a["rate"])]
    pos = "-" if float(a["ratio"]) == 0 else a["position"]
    st = lambda r: "yes" if float(r["drain_ms_after_send_end"]) > 1000 else "no"
    dc = lambda r: "-" if r["batches_failed"] == "0" else f1(r["diag_cpu_p50_ms"])
    print(f"| {a['ratio']} | {pos} | {a['rate']} | {b['batches_failed']} / {a['batches_failed']} | {dc(b)} / {dc(a)} | {f(b['fallback_cpu_ms_per_s'],'rate')} / {f(a['fallback_cpu_ms_per_s'],'rate')} | "
          f"{f(b['lat_valid_p50_ms'])} / {f(a['lat_valid_p50_ms'])} | {f(b['lat_valid_p99_ms'])} / {f(a['lat_valid_p99_ms'])} | {f(b['inflight_max'],'int')} / {f(a['inflight_max'],'int')} | "
          f"{f(b['drain_ms_after_send_end'],'int')} / {f(a['drain_ms_after_send_end'],'int')} | {st(b)} / {st(a)} |")
print("\n### diagnostics\n")
for be in sorted(by):
    for r in by[be]:
        print(be, r["cell"], "pass", r["test_pass"], "inv_acc", r["invalid_accepted"], "val_rej", r["valid_rejected"], "unassigned", r["items_unassigned"],
              "req-items", r["requests_minus_items"], "disagree", f"{float(r['assign_time_vs_seq_disagree']):.3f}", "failed_wo_invalid", r["failed_batches_without_invalid_item"],
              "limit", r["flush_limit"], "busy", f"{float(r['verifier_busy_frac']):.3f}", "fb_unattr", r["fallbacks_unattributed"], "classes", r["failed_error_classes"])
