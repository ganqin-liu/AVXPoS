"""Live-node verifier queue wait from Prysm's own gossip_batch trace events.

Per batch the tracer records queue_wait_{p50,p95,max}_ns over the messages of
that batch (time from entering the batch verifier's queue to the batch being
verified). Statistics comparable across the blst and AVXPoS traces:
  * request-weighted median and p99 of the per-batch median wait;
  * p50 / p99 over batches of the per-batch maximum wait (the slowest message
    of each batch).
Optional --from-ns trims events before a window start (same rule as t1stat.py).
Usage: live_queue.py LABEL=TRACE.jsonl [...]
"""
import json
import sys


def wq(pairs, q):
    """Weighted quantile of (value, weight) pairs."""
    pairs = sorted(pairs)
    tot = sum(w for _, w in pairs)
    acc = 0
    for v, w in pairs:
        acc += w
        if acc >= q * tot:
            return v
    return float("nan")


def q(vals, p):
    vals = sorted(vals)
    if not vals:
        return float("nan")
    k = max(0, min(len(vals) - 1, int(round(p * len(vals) + 0.5)) - 1))
    return vals[k]


print("label,batches,requests,limit_flushes,w_median_of_batch_p50_ms,w_p99_of_batch_p50_ms,batch_max_p50_ms,batch_max_p99_ms")
for arg in sys.argv[1:]:
    label, path = arg.split("=", 1)
    p50w, maxes, req, lim, nb = [], [], 0, 0, 0
    with open(path) as f:
        for line in f:
            if '"gossip_batch"' not in line:
                continue
            e = json.loads(line)
            if e.get("kind") != "gossip_batch" or "queue_wait_p50_ns" not in e:
                continue
            r = e.get("requests", 0)
            nb += 1
            req += r
            lim += e.get("flush_reason") == "limit"
            p50w.append((e["queue_wait_p50_ns"] / 1e6, r))
            maxes.append(e["queue_wait_max_ns"] / 1e6)
    print(f"{label},{nb},{req},{lim},{wq(p50w, .5):.3f},{wq(p50w, .99):.3f},{q(maxes, .5):.3f},{q(maxes, .99):.3f}")
