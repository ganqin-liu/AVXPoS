"""Split valid-item latency into verifier queue delay and verification, per cell.

For every cell directory (items.csv + trace.jsonl from the pollution/flush harness):
  * items are assigned to gossip batches exactly as analyze_pollution.py does
    (batches ordered by start, items ordered by call time, consecutive chunks of
    `requests` items);
  * queue delay of an item = start of its batch - arrival (time spent waiting in
    Prysm's verifier, including the flush timer, before its batch is verified);
  * verification part = done - start of its batch.
Cross-check: Prysm's own tracer reports per-batch queue_wait_{p50,p95,max}; we
print the median of per-batch queue_wait_p50 next to ours.

Usage: queue_delay.py RESULTS_DIR [RESULTS_DIR ...]   (each with blst/ and opt/ cell dirs)
Output: one CSV row per cell on stdout.
"""
import csv
import json
import sys
from pathlib import Path


def pct(v, q):
    if not v:
        return float("nan")
    v = sorted(v)
    k = max(0, min(len(v) - 1, int(round(q * len(v) + 0.5)) - 1))  # nearest rank
    return v[k]


def cell_stats(cell: Path):
    items = []
    with (cell / "items.csv").open() as f:
        for r in csv.DictReader(f):
            items.append((int(r["arrival_ns"]), int(r["call_ns"]), int(r["done_ns"]), r["invalid"] == "1"))
    batches = []
    with (cell / "trace.jsonl").open() as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                e = json.loads(line)
            except json.JSONDecodeError:
                continue
            if e.get("kind") != "gossip_batch":
                continue
            end = e["time_unix_ns"]
            dur = e.get("duration_ns", 0)
            batches.append((end - dur, e.get("requests", 0), e.get("queue_wait_p50_ns", 0)))
    batches.sort()
    ordered = sorted(items, key=lambda it: it[1])
    qd, ver, lat = [], [], []
    pos = 0
    for start, req, _ in batches:
        for it in ordered[pos:pos + req]:
            arrival, _call, done, invalid = it
            if invalid or not done:
                continue
            qd.append(start - arrival)
            ver.append(done - start)
            lat.append(done - arrival)
        pos += req
    tracer_p50 = pct([b[2] for b in batches], 0.5)
    ms = lambda x: x / 1e6
    return {
        "valid_items": len(qd), "unassigned": max(0, len(ordered) - pos),
        "qd_p50": ms(pct(qd, .5)), "qd_p99": ms(pct(qd, .99)), "qd_mean": ms(sum(qd) / len(qd)) if qd else float("nan"),
        "ver_p50": ms(pct(ver, .5)), "ver_p99": ms(pct(ver, .99)),
        "lat_p50": ms(pct(lat, .5)), "lat_p99": ms(pct(lat, .99)),
        "tracer_batch_qwait_p50_median": ms(tracer_p50),
    }


def main():
    w = None
    for d in sys.argv[1:]:
        root = Path(d)
        for be in ("blst", "opt"):
            for cell in sorted((root / be).iterdir()):
                if not (cell / "items.csv").is_file():
                    continue
                row = {"results": root.name, "backend": be, "cell": cell.name}
                row.update(cell_stats(cell))
                if w is None:
                    w = csv.DictWriter(sys.stdout, fieldnames=list(row))
                    w.writeheader()
                w.writerow({k: (f"{v:.3f}" if isinstance(v, float) else v) for k, v in row.items()})


if __name__ == "__main__":
    main()
