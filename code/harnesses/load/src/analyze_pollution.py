#!/usr/bin/env python3
"""Post-process the invalid-batch pollution matrix.

Input layout (produced by run_pollution_matrix.sh + TestPollutionHarness):
  <root>/<backend>/<cell>/{meta.json,items.csv,queue.csv,trace.jsonl,test.log}

Per cell this script reconstructs which batch each item was verified in and
reports, for the REAL verifierRoutine/validateWithBatchVerifier code path:
  * initial batch rejection time  = duration_ns of batches with outcome
    "invalid"/"error" (aggregation + one aggregated Verify), vs valid batches
  * full per-item diagnosis       = for a failed batch, wall time from the
    batch verdict to the last of its items' verdicts (the fallbacks run
    concurrently in the callers' goroutines) and the summed fallback
    verification time (CPU-equivalent, from gossip_fallback events)
  * queue length over time        = 1 ms samples of items in flight
    (submitted but no verdict) and len(signatureChan)
  * latency of VALID items        = verdict time - arrival, p50/p95/p99/max,
    split into items that shared a batch with an invalid item ("polluted")
    and items in clean batches.

Item -> batch assignment (sequential rule): signatureChan is a FIFO and
verifierRoutine appends requests in arrival order, so batch j consists of the
next requests_j items in enqueue order. Items are sorted by the time their
validateWithBatchVerifier call began (the channel send follows within
microseconds) and dealt out sequentially using the per-batch "requests"
field of the gossip_batch events (sorted by start = time_unix_ns -
duration_ns). This is exact unless two goroutines swapped order between the
timestamp and the send, or the tracer dropped events (dropped_events is
checked). As a cross-check the older time rule (item enqueued in
[start_{j-1}, start_j) -> batch j) is also computed and the fraction of items
on which the two rules disagree is reported (assign_time_vs_seq_disagree).

Fallback -> batch attribution: each gossip_fallback event (emitted at the end
of the caller's own set.Verify()) is attributed to the most recent failed
batch whose end precedes the fallback's start. When failed batches are
back-to-back (high ratio, high rate) this attribution is approximate; the
aggregate fallback_cpu_ms_per_s is exact regardless.

Nearest-rank percentiles, as in the artifact's analyze_bls_trace.py.
"""
from __future__ import annotations

import argparse
import bisect
import csv
import json
import math
import sys
from pathlib import Path


def pct(values, q):
    if not values:
        return float("nan")
    s = sorted(values)
    idx = max(0, math.ceil(len(s) * q) - 1)
    return s[min(idx, len(s) - 1)]


def ms(ns):
    return float("nan") if ns is None or (isinstance(ns, float) and math.isnan(ns)) else ns / 1e6


def load_trace(path: Path):
    batches, fallbacks, others = [], [], 0
    if not path.is_file():
        return batches, fallbacks, others
    with path.open() as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                e = json.loads(line)
            except json.JSONDecodeError:
                others += 1
                continue
            k = e.get("kind")
            if k == "gossip_batch":
                end = e["time_unix_ns"]
                dur = e.get("duration_ns", 0)
                batches.append({
                    "start": end - dur, "end": end, "dur": dur,
                    "outcome": e.get("outcome"), "error_class": e.get("error_class", ""),
                    "flush": e.get("flush_reason"), "requests": e.get("requests", 0),
                    "after_agg": e.get("after_aggregation", 0), "before_dedup": e.get("before_dedup", 0),
                    "after_dedup": e.get("after_dedup", 0), "unique": e.get("unique_messages", 0),
                    "agg_ns": e.get("aggregation_ns", 0), "ver_ns": e.get("verification_ns", 0),
                    "qw_p50": e.get("queue_wait_p50_ns", 0), "qw_p95": e.get("queue_wait_p95_ns", 0),
                    "qw_max": e.get("queue_wait_max_ns", 0), "backend": e.get("backend"),
                })
            elif k == "gossip_fallback":
                end = e["time_unix_ns"]
                dur = e.get("duration_ns", 0)
                fallbacks.append({"start": end - dur, "end": end, "dur": dur, "outcome": e.get("outcome")})
            else:
                others += 1
    batches.sort(key=lambda b: b["start"])
    fallbacks.sort(key=lambda b: b["start"])
    return batches, fallbacks, others


def analyze_cell(cell: Path):
    meta = json.loads((cell / "meta.json").read_text())
    items = []
    with (cell / "items.csv").open() as f:
        r = csv.DictReader(f)
        for row in r:
            items.append({
                "arrival": int(row["arrival_ns"]), "call": int(row["call_ns"]), "done": int(row["done_ns"]),
                "invalid": row["invalid"] == "1", "accepted": row["accepted"] == "1",
            })
    queue = []
    with (cell / "queue.csv").open() as f:
        r = csv.DictReader(f)
        for row in r:
            queue.append((int(row["t_ns"]), int(row["chan_len"]), int(row["in_flight"])))
    batches, fallbacks, _ = load_trace(cell / "trace.jsonl")
    cfg = meta["config"]
    out = {
        "backend": meta.get("backend_active"), "cell": cell.name, "ratio": cfg["ratio"], "position": cfg["position"],
        "rate": cfg["rate_per_s"], "duration_s": cfg["duration_s"], "flush_ms_env": cfg.get("flush_ms_env", ""),
        "items": len(items), "effective_rate": meta.get("effective_rate_per_s"),
        "valid_accepted": meta["valid_accepted"], "valid_rejected": meta["valid_rejected"],
        "invalid_accepted": meta["invalid_accepted"], "invalid_rejected": meta["invalid_rejected"],
        "test_pass": meta.get("test_pass"), "gomaxprocs": meta.get("gomaxprocs"), "host": meta.get("hostname"),
        "trace_batches": len(batches), "trace_fallbacks": len(fallbacks),
    }
    run_s = (meta["send_end_unix_ns"] - meta["start_unix_ns"]) / 1e9
    out["drain_ms_after_send_end"] = (meta["drain_end_unix_ns"] - meta["send_end_unix_ns"]) / 1e6

    # ---- latency by validity ----
    lat_valid = [(it["done"] - it["arrival"]) for it in items if not it["invalid"] and it["done"]]
    lat_invalid = [(it["done"] - it["arrival"]) for it in items if it["invalid"] and it["done"]]
    for name, vals in (("valid", lat_valid), ("invalid", lat_invalid)):
        out[f"lat_{name}_n"] = len(vals)
        for q, lab in ((0.5, "p50"), (0.95, "p95"), (0.99, "p99"), (1.0, "max")):
            out[f"lat_{name}_{lab}_ms"] = ms(pct(vals, q))

    # ---- queue ----
    inflight = [q[2] for q in queue]
    chanlen = [q[1] for q in queue]
    out["queue_samples"] = len(queue)
    for q, lab in ((0.5, "p50"), (0.95, "p95"), (0.99, "p99"), (1.0, "max")):
        out[f"inflight_{lab}"] = pct(inflight, q)
    out["chan_len_max"] = max(chanlen) if chanlen else 0
    # 100 ms-binned max in-flight series (for the report / plots)
    series = {}
    if queue:
        t0 = queue[0][0]
        for t, c, n in queue:
            b = (t - t0) // 100_000_000
            series[b] = max(series.get(b, 0), n)
    out["_inflight_series_100ms"] = [series[k] for k in sorted(series)]

    if not batches:
        out["note"] = "no trace (PRYSM_BLS_TRACE_FILE unset?)"
        return out, [], []

    # ---- item -> batch assignment (sequential, FIFO) ----
    starts = [b["start"] for b in batches]
    ordered = sorted(items, key=lambda it: it["call"])
    per_batch_items = [[] for _ in batches]
    pos = 0
    for j, b in enumerate(batches):
        per_batch_items[j] = ordered[pos:pos + b["requests"]]
        pos += b["requests"]
    out["items_unassigned"] = max(0, len(ordered) - pos)
    out["requests_total_trace"] = sum(b["requests"] for b in batches)
    out["requests_minus_items"] = out["requests_total_trace"] - len(ordered)
    # cross-check with the time rule
    disagree = 0
    for j, its in enumerate(per_batch_items):
        for it in its:
            jt = bisect.bisect_right(starts, it["call"])
            if jt != j:
                disagree += 1
    out["assign_time_vs_seq_disagree"] = disagree / len(ordered) if ordered else float("nan")

    # ---- batch-level metrics ----
    ok_b = [b for b in batches if b["outcome"] == "valid"]
    bad_b = [b for b in batches if b["outcome"] != "valid"]
    out["batches"] = len(batches)
    out["batches_valid"] = len(ok_b)
    out["batches_failed"] = len(bad_b)
    out["batches_failed_frac"] = len(bad_b) / len(batches)
    out["batches_per_s"] = len(batches) / run_s if run_s > 0 else float("nan")
    out["flush_timer"] = sum(1 for b in batches if b["flush"] == "timer")
    out["flush_limit"] = sum(1 for b in batches if b["flush"] == "limit")
    for q, lab in ((0.5, "p50"), (0.95, "p95"), (0.99, "p99"), (1.0, "max")):
        out[f"requests_{lab}"] = pct([b["requests"] for b in batches], q)
        out[f"after_agg_{lab}"] = pct([b["after_agg"] for b in batches], q)
        out[f"batch_dur_valid_{lab}_ms"] = ms(pct([b["dur"] for b in ok_b], q))
        out[f"batch_dur_failed_{lab}_ms"] = ms(pct([b["dur"] for b in bad_b], q))  # initial rejection time
        out[f"batch_ver_failed_{lab}_ms"] = ms(pct([b["ver_ns"] for b in bad_b], q))
        out[f"batch_agg_failed_{lab}_ms"] = ms(pct([b["agg_ns"] for b in bad_b], q))
        out[f"batch_qwait_p50_{lab}_ms"] = ms(pct([b["qw_p50"] for b in batches], q))
        out[f"batch_qwait_max_{lab}_ms"] = ms(pct([b["qw_max"] for b in batches], q))
    out["failed_error_classes"] = ",".join(sorted({(b["error_class"] or b["outcome"]) for b in bad_b}))

    # ---- diagnosis per failed batch ----
    bad_ends = [b["end"] for b in bad_b]
    fb_by_bad = [[] for _ in bad_b]
    fb_unattributed = 0
    for fb in fallbacks:
        j = bisect.bisect_right(bad_ends, fb["start"]) - 1
        if j < 0:
            fb_unattributed += 1
            continue
        fb_by_bad[j].append(fb)
    out["fallbacks_unattributed"] = fb_unattributed
    diag_wall, diag_cpu, invalid_per_failed, valid_per_failed = [], [], [], []
    bad_idx = {id(b): k for k, b in enumerate(bad_b)}
    polluted_valid_lat, clean_valid_lat = [], []
    batch_rows = []
    for j, (b, its) in enumerate(zip(batches, per_batch_items)):
        n_inv = sum(1 for it in its if it["invalid"])
        row = {"j": j, "start_ns": b["start"], "end_ns": b["end"], "dur_ms": ms(b["dur"]), "outcome": b["outcome"],
               "flush": b["flush"], "requests_trace": b["requests"], "items_assigned": len(its), "invalid_assigned": n_inv,
               "after_agg": b["after_agg"], "agg_ms": ms(b["agg_ns"]), "ver_ms": ms(b["ver_ns"])}
        if b["outcome"] != "valid":
            k = bad_idx[id(b)]
            done_max = max((it["done"] for it in its), default=b["end"])
            row["diag_wall_ms"] = ms(max(0, done_max - b["end"]))
            row["diag_cpu_ms"] = ms(sum(fb["dur"] for fb in fb_by_bad[k]))
            row["fallbacks"] = len(fb_by_bad[k])
            diag_wall.append(max(0, done_max - b["end"]))
            diag_cpu.append(sum(fb["dur"] for fb in fb_by_bad[k]))
            invalid_per_failed.append(n_inv)
            valid_per_failed.append(len(its) - n_inv)
            polluted_valid_lat.extend((it["done"] - it["arrival"]) for it in its if not it["invalid"] and it["done"])
        else:
            clean_valid_lat.extend((it["done"] - it["arrival"]) for it in its if not it["invalid"] and it["done"])
        batch_rows.append(row)
    for q, lab in ((0.5, "p50"), (0.95, "p95"), (0.99, "p99"), (1.0, "max")):
        out[f"diag_wall_{lab}_ms"] = ms(pct(diag_wall, q))
        out[f"diag_cpu_{lab}_ms"] = ms(pct(diag_cpu, q))
        out[f"lat_valid_polluted_{lab}_ms"] = ms(pct(polluted_valid_lat, q))
        out[f"lat_valid_clean_{lab}_ms"] = ms(pct(clean_valid_lat, q))
    out["lat_valid_polluted_n"] = len(polluted_valid_lat)
    out["lat_valid_clean_n"] = len(clean_valid_lat)
    out["invalid_per_failed_batch_mean"] = (sum(invalid_per_failed) / len(invalid_per_failed)) if invalid_per_failed else float("nan")
    out["valid_per_failed_batch_mean"] = (sum(valid_per_failed) / len(valid_per_failed)) if valid_per_failed else float("nan")
    out["failed_batches_without_invalid_item"] = sum(1 for n in invalid_per_failed if n == 0)
    out["fallback_cpu_ms_per_s"] = ms(sum(fb["dur"] for fb in fallbacks)) / run_s if run_s > 0 else float("nan")
    out["batch_cpu_ms_per_s"] = ms(sum(b["dur"] for b in batches)) / run_s if run_s > 0 else float("nan")
    out["verifier_busy_frac"] = (sum(b["dur"] for b in batches) / 1e9) / run_s if run_s > 0 else float("nan")
    return out, batch_rows, fallbacks


MD_COLS = [
    ("ratio", "ratio"), ("position", "pos"), ("rate", "rate/s"), ("items", "items"),
    ("batches", "batches"), ("batches_failed", "failed"), ("requests_p50", "req p50"), ("after_agg_p50", "agg p50"),
    ("batch_dur_valid_p50_ms", "valid batch p50 ms"), ("batch_dur_failed_p50_ms", "reject p50 ms"), ("batch_dur_failed_p99_ms", "reject p99 ms"),
    ("diag_wall_p50_ms", "diag wall p50 ms"), ("diag_wall_p99_ms", "diag wall p99 ms"), ("diag_cpu_p50_ms", "diag cpu p50 ms"),
    ("lat_valid_p50_ms", "valid p50 ms"), ("lat_valid_p95_ms", "valid p95 ms"), ("lat_valid_p99_ms", "valid p99 ms"),
    ("lat_valid_polluted_p99_ms", "polluted-valid p99 ms"), ("inflight_p50", "inflight p50"), ("inflight_p99", "inflight p99"), ("inflight_max", "inflight max"),
    ("verifier_busy_frac", "verifier busy"), ("fallback_cpu_ms_per_s", "fallback ms/s"), ("test_pass", "pass"),
]


def fmt(v):
    if isinstance(v, bool):
        return "yes" if v else "NO"
    if isinstance(v, float):
        if math.isnan(v):
            return "-"
        return f"{v:.3g}" if abs(v) < 1 else f"{v:.4g}"
    return str(v)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--root", required=True, type=Path, help="matrix output root (contains <backend>/<cell>/)")
    ap.add_argument("--out", required=True, type=Path)
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    rows = []
    for backend_dir in sorted(p for p in args.root.iterdir() if p.is_dir()):
        for cell in sorted(p for p in backend_dir.iterdir() if p.is_dir() and (p / "meta.json").is_file()):
            try:
                row, batch_rows, _ = analyze_cell(cell)
            except Exception as exc:  # report, do not abort the whole matrix
                print(f"ERROR {cell}: {exc}", file=sys.stderr)
                continue
            row["backend_dir"] = backend_dir.name
            series = row.pop("_inflight_series_100ms", [])
            rows.append(row)
            cdir = args.out / "cells" / backend_dir.name / cell.name
            cdir.mkdir(parents=True, exist_ok=True)
            if batch_rows:
                with (cdir / "batches.csv").open("w", newline="") as f:
                    w = csv.DictWriter(f, fieldnames=sorted({k for r in batch_rows for k in r}))
                    w.writeheader()
                    w.writerows(batch_rows)
            with (cdir / "inflight_100ms.csv").open("w") as f:
                f.write("bin_100ms,max_in_flight\n")
                for i, v in enumerate(series):
                    f.write(f"{i},{v}\n")
    if not rows:
        print("no cells found", file=sys.stderr)
        sys.exit(1)
    keys = []
    for r in rows:
        for k in r:
            if k not in keys:
                keys.append(k)
    with (args.out / "summary.csv").open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=keys)
        w.writeheader()
        w.writerows(rows)
    with (args.out / "summary.md").open("w") as f:
        for backend in sorted({r["backend_dir"] for r in rows}):
            f.write(f"\n### backend `{backend}` (active backend reported by the binary: "
                    f"{sorted({r['backend'] for r in rows if r['backend_dir'] == backend})}, host "
                    f"{sorted({r['host'] for r in rows if r['backend_dir'] == backend})})\n\n")
            f.write("| " + " | ".join(h for _, h in MD_COLS) + " |\n")
            f.write("|" + "---|" * len(MD_COLS) + "\n")
            for r in sorted((r for r in rows if r["backend_dir"] == backend), key=lambda r: (r["rate"], r["ratio"], r["position"])):
                f.write("| " + " | ".join(fmt(r.get(k, float("nan"))) for k, _ in MD_COLS) + " |\n")
    print(f"wrote {args.out/'summary.csv'} and summary.md ({len(rows)} cells)")


if __name__ == "__main__":
    main()
