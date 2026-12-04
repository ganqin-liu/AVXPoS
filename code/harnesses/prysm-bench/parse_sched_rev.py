#!/usr/bin/env python3
"""Revised Miller scheduler vs best grouping (re-measured) and vs the inherited scheduler (earlier measurement).
Usage: parse_sched_rev.py <exp1-rev dir> <exp1-api dir> -> <exp1-rev>/parsed/sched.md"""
import statistics, sys
from collections import defaultdict
from pathlib import Path
REV, OLD = Path(sys.argv[1]), Path(sys.argv[2])
def load(paths):
    M = defaultdict(list)
    for p in paths:
        for line in p.read_text().splitlines():
            f = line.split(',')
            if f[0] == 'M': M[(f[1], int(f[2]))].append(float(f[5]))
    return {k: statistics.median(v) for k, v in M.items()}
new = load([REV / 'raw/sched.csv']); old = load([OLD / 'raw/sched.csv', OLD / 'raw/schedwide.csv'])
cmul = new[('narrow', 4)] - new[('narrow', 3)] - new[('narrow', 1)]
LIMIT = {'narrow': 3, 'w2': 16, 'w4': 16, 'w8': 64}
best = {0: 0.0}
for n in range(1, 65):
    best[n] = min(new[(k, c)] + best[n - c] + (cmul if n - c else 0)
                  for k, lim in LIMIT.items() for c in range(1, min(lim, n) + 1) if (k, c) in new)
out = ['## Revised Miller scheduler (cycles per pair; turbo off, CPU 1, median of 3 rounds)\n',
       '| n | revised scheduler | best grouping (re-measured) | revised vs best | inherited scheduler (earlier run) | revised vs inherited |',
       '|---:|---:|---:|---:|---:|---:|']
worst = 0
for n in range(1, 65):
    s = new[('sched', n)]; b = best[n]; o = old[('sched', n)]; worst = max(worst, s / b - 1)
    out.append(f'| {n} | {s / n:,.0f} | {b / n:,.0f} | {100 * (s / b - 1):+.1f}% | {o / n:,.0f} | {100 * (s / o - 1):+.1f}% |')
out.insert(1, f'revised scheduler is within {100 * worst:.1f}% of the best grouping at every n\n')
(REV / 'parsed').mkdir(exist_ok=True); (REV / 'parsed/sched.md').write_text('\n'.join(out) + '\n'); print('\n'.join(out))
