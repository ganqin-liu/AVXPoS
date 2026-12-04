#!/usr/bin/env python3
"""Parse sched.csv: Miller path costs, optimal split by DP vs the inherited scheduler; window sweep.
Usage: python3 -I parse_sched.py <exp1 dir>  -> parsed/sched.md, parsed/sched.json"""
import json, statistics, sys
from collections import defaultdict
from pathlib import Path
E = Path(sys.argv[1]); M = defaultdict(list); W = defaultdict(list)
for line in (E / 'raw/sched.csv').read_text().splitlines():
    f = line.split(',')
    if f[0] == 'M': M[(f[1], int(f[2]))].append(float(f[5]))
    if f[0] == 'W': W[(int(f[1]), f[2], int(f[3]))].append(float(f[6]))
m = {k: statistics.median(v) for k, v in M.items()}; w = {k: statistics.median(v) for k, v in W.items()}
spread = max((max(v) - min(v)) / statistics.median(v) for v in list(M.values()) + list(W.values()))
paths = ['narrow', 'w2', 'w4', 'w8']
# combine cost of two Miller products, from narrow chunks: narrow(4) = narrow(3) + narrow(1) + mul
cmul = m[('narrow', 4)] - m[('narrow', 3)] - m[('narrow', 1)]
# DP: best(n) = min over single calls of any path on k=n pairs, or best(a)+best(n-a)+cmul
single = {n: min((m[(pth, n)], pth) for pth in paths) for n in range(1, 17)}
best = {}
for n in range(1, 17):
    cand = [(single[n][0], f'{single[n][1]}({n})')]
    for a in range(1, n // 2 + 1):
        cand.append((best[a][0] + best[n - a][0] + cmul, f'{best[n - a][1]} + {best[a][1]}'))
    best[n] = min(cand)
out = ['## Miller loop, cycles per pair (turbo off, CPU 1, median of 5 rounds)\n',
       f'max relative spread over rounds, all rows: {100 * spread:.2f}%; product-combine cost (derived) {cmul:,.0f} cycles\n',
       '| n | narrow | 2-way | 4-way | 8-way | scheduler (inherited) | best found | best/pair | scheduler vs best |',
       '|---:|---:|---:|---:|---:|---:|---|---:|---:|']
js = {'miller': {}, 'window': {}, 'cmul': cmul}
for n in range(1, 17):
    row = [m[(pth, n)] / n for pth in paths]; s = m[('sched', n)]
    out.append(f"| {n} | " + ' | '.join(f'{x:,.0f}' for x in row) +
               f" | {s / n:,.0f} | {best[n][1]} | {best[n][0] / n:,.0f} | {100 * (s / best[n][0] - 1):+.1f}% |")
    js['miller'][n] = dict(per_pair={pth: m[(pth, n)] / n for pth in paths}, sched_per_pair=s / n,
                           best=best[n][1], best_per_pair=best[n][0] / n)
out += ['', '## Scalar multiplication, 64-bit scalars, native R52, row scan: cycles per point (turbo off, CPU 1)\n',
        '| width | group | w=3 | w=4 | w=5 | w=6 | best | shipped (w=4) vs best |', '|---:|---|---:|---:|---:|---:|---:|---:|']
for width in (1, 2, 4, 8):
    for g in ('G1', 'G2'):
        c = {win: w[(width, g, win)] / width for win in (3, 4, 5, 6)}; b = min(c, key=c.get)
        out.append(f'| {width} | {g} | ' + ' | '.join(f'{c[x]:,.0f}' for x in (3, 4, 5, 6)) +
                   f' | {b} | {100 * (c[4] / c[b] - 1):+.2f}% |')
        js['window'][f'{width}/{g}'] = c
(E / 'parsed').mkdir(exist_ok=True)
(E / 'parsed/sched.md').write_text('\n'.join(out) + '\n'); (E / 'parsed/sched.json').write_text(json.dumps(js, indent=1))
print('\n'.join(out))
