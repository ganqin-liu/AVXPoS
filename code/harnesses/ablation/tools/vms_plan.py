#!/usr/bin/env python3
"""Model of the Prysm VMS range plan and the native widths it induces.

Re-implements, without importing anything from the read-only trees:
  avxbridge/bridge.go  chooseMAVBatchWorkers, batchAwareMAVWorkers,
                       mavWorkerItemsCeil, splitMAVBatchRanges, cgo crossings
  src/generated/vms8_aggregate.h  64-item chunks, select_fused_batch_case
  src/pairing_r52_schedule.c      r52_miller_scheduled grouping
The worker-planning code is identical in avxpos-artifact and avxpos4 (diffed).
Usage: vms_plan.py [--gomaxprocs 4] [--md]
"""
import argparse
from collections import Counter

SIZES = (1, 3, 4, 6, 8, 16, 32, 128, 1000)
PLANS = (("default", None), ("Z32 (PRYSM_AVX_BATCH_WORKERS=32)", "32"),
         ("W1 (PRYSM_AVX_BATCH_WORKERS=1048576)", "1048576"),
         ("auto (PRYSM_AVX_BATCH_WORKERS=auto)", "auto"), ("single (PRYSM_AVX_BATCH_WORKERS=1)", "1"))


def choose(n, gomax, env):
    if n <= 0:
        return 1
    if env is not None:
        if env == "auto":
            w = min(gomax, n)
            if w < 1:
                return 1
            if n < 2 * w:
                w = (n + 1) // 2
            return max(w, 1)
        v = int(env)
        return 1 if v < 1 else (n if v > n else v)
    return max(1, min(gomax, n))


def ceil_items(t):
    t = max(t, 1)
    for lim in (1, 2, 4, 8, 12, 16, 24):
        if t <= lim:
            return lim
    return ((t + 7) // 8) * 8


def split(n, w):
    w = max(1, min(w, n))
    s = ceil_items((n + w - 1) // w)
    return [min(s, n - a) for a in range(0, n, s)]


def miller(k):
    out = []
    while k > 0:
        t = min(k, 64)
        if t <= 3:
            out.append(f"N{t}")
        elif t in (5, 9, 13):
            out.append(f"W4({t-1})+N1")
        elif t == 6:
            out.append("W2(6)")
        elif t < 14:
            out.append(f"W4({t})")
        else:
            out.append(f"W8({t})")
        k -= t
    return out


def frontend(k):
    out = []
    while k > 0:
        t = min(k, 64)
        b = 0
        while b < t:
            c = 8 if t - b >= 8 else t - b
            out.append(c)
            b += c
        k -= t
    return out


def plan(n, gomax, env):
    w = choose(n, gomax, env)
    if w < 2:
        ranges, path, cgo = [n], "single-ctx", 4
    else:
        ranges, path = split(n, w), "multi"
        cgo = 5 * len(ranges) + 4
    fr, mi = Counter(), Counter()
    for r in ranges:
        fr.update(frontend(r))
        mi.update(miller(r))
    return dict(n=n, path=path, ranges=len(ranges), sizes=dict(sorted(Counter(ranges).items())),
                frontend=dict(sorted(fr.items())), miller=dict(mi), cgo_crossings=cgo,
                merges=max(len(ranges) - 1, 0) + (1 if path == "multi" else 0))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--gomaxprocs", type=int, default=4)
    a = ap.parse_args()
    print(f"# VMS range plans at GOMAXPROCS={a.gomaxprocs} (model of bridge.go + vms8 route)\n")
    print("frontend = item count per native frontend call (5-7 run on padded 8-lane kernels, 3 on 4-lane);")
    print("miller = r52_miller_scheduled groups per 64-item chunk (N = narrow single-instance loop, Wk = k-lane);")
    print("cgo = native calls per VMS call (single: 4; multi: 5R+4); merges = BLST context merges.\n")
    for label, env in PLANS:
        print(f"## {label}\n")
        print("| n | path | ranges | range sizes | frontend calls by width | Miller groups | cgo | merges |")
        print("|---:|---|---:|---|---|---|---:|---:|")
        for n in SIZES:
            p = plan(n, a.gomaxprocs, env)
            print(f"| {n} | {p['path']} | {p['ranges']} | {p['sizes']} | {p['frontend']} | {p['miller']} | "
                  f"{p['cgo_crossings']} | {p['merges']} |")
        print()


if __name__ == "__main__":
    main()
