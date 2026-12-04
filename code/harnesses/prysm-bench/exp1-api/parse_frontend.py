#!/usr/bin/env python3
"""Front-end stage widths: inherited route vs best composition (DP over 8/4/2/1-wide calls).
Usage: python3 -I parse_frontend.py <exp1 dir> -> parsed/frontend.md, parsed/frontend.json"""
import json, statistics, sys
from collections import defaultdict
from pathlib import Path
E = Path(sys.argv[1]); R = defaultdict(list)
for line in (E / 'raw/frontend.csv').read_text().splitlines():
    f = line.split(',')
    if f[0] == 'F': R[(f[1], int(f[2]), int(f[3]))].append(float(f[6]))
C = {k: statistics.median(v) for k, v in R.items()}
spread = max((max(v) - min(v)) / statistics.median(v) for v in R.values())
ADD = C[('add_g2', 1, 1)]
def cost(stage, w, k):
    if stage == 'decode': return C[('decode', w, k)] if ('decode', w, k) in C else C[('decode', w, w)]
    return C[(stage, w, w)]
# inherited production route (src/generated/vms8_aggregate.h, production configuration), per chunk of n <= 8
ROUTE = {
    'decode':  {1: [1], 2: [2], 3: [4], 4: [4], 5: [8], 6: [8], 7: [8], 8: [8]},
    'sub_g2':  {1: [1], 2: [2], 3: [4], 4: [4], 5: [8], 6: [8], 7: [8], 8: [8]},
    'pmul_g1': {1: [1], 2: [2], 3: [4], 4: [4], 5: [8], 6: [8], 7: [8], 8: [8]},
    'sum_g2':  {1: [1], 2: [2], 3: [4], 4: [4], 5: [4, 1], 6: [4, 2], 7: [8], 8: [8]},
    'hash':    {1: [1], 2: [2], 3: [4], 4: [4], 5: [4, 1], 6: [8], 7: [8], 8: [8]},
}
WIDTHS = {'decode': (8, 4, 2, 1), 'sub_g2': (8, 4, 2, 1), 'pmul_g1': (8, 4, 2, 1), 'sum_g2': (8, 4, 2, 1), 'hash': (8, 4, 2, 1)}
def comp_cost(stage, blocks, n):
    rem, tot = n, 0.0
    for w in blocks:
        k = min(w, rem); tot += cost(stage, w, k); rem -= k
    assert rem == 0, (stage, blocks, n)
    return tot + (ADD * (len(blocks) - 1) if stage == 'sum_g2' else 0)
def best(stage, n, memo={}):
    if n == 0: return (0.0, [])
    key = (stage, n)
    if key in memo: return memo[key]
    opts = []
    for w in WIDTHS[stage]:
        k = min(w, n); sub = best(stage, n - k)
        opts.append((cost(stage, w, k) + sub[0] + (ADD if stage == 'sum_g2' and sub[1] else 0), [w] + sub[1]))
    memo[key] = min(opts); return memo[key]
# whole range absorption cost of opt per n (experiment 1 C-level, cycles per range)
capi = json.loads((E / 'parsed/tables.json').read_text())
whole = {n: capi[f'capi/agg/{n}']['opt'] * n for n in range(1, 9)}
out = ['## Front-end stage widths: inherited route vs best composition (cycles per call, turbo off, CPU 1, median of 5)\n',
       f'max relative spread over rounds: {100 * spread:.2f}%; G2 partial-sum combine (blst_p2_add) {ADD:,.0f} cycles\n',
       '| stage | n | route | route cycles | best | best cycles | route vs best |', '|---|---:|---|---:|---|---:|---:|']
js = {'per_width': {f'{k[0]}/{k[1]}/{k[2]}': v for k, v in C.items()}, 'stages': {}, 'total': {}}
tot_route = defaultdict(float); tot_best = defaultdict(float)
for st in ROUTE:
    for n in range(1, 9):
        rc = comp_cost(st, ROUTE[st][n], n); bc, bb = best(st, n)
        bb = sorted(bb, reverse=True); tot_route[n] += rc; tot_best[n] += bc
        fmt = lambda b: '+'.join(map(str, b)) + (' (padded)' if sum(b) > n else '')
        out.append(f'| {st} | {n} | {fmt(ROUTE[st][n])} | {rc:,.0f} | {fmt(bb)} | {bc:,.0f} | {100 * (rc / bc - 1):+.1f}% |')
        js['stages'][f'{st}/{n}'] = dict(route=ROUTE[st][n], route_cycles=rc, best=bb, best_cycles=bc)
out += ['', '## Sum over the five front-end stages, per range of n items\n',
        '| n | route front end | best front end | saving | saving as share of the whole opt range absorption (exp. 1 C-level) |',
        '|---:|---:|---:|---:|---:|']
for n in range(1, 9):
    s = tot_route[n] - tot_best[n]
    out.append(f'| {n} | {tot_route[n]:,.0f} | {tot_best[n]:,.0f} | {s:,.0f} | {100 * s / whole[n]:.1f}% |')
    js['total'][n] = dict(route=tot_route[n], best=tot_best[n], whole_opt=whole[n])
(E / 'parsed/frontend.md').write_text('\n'.join(out) + '\n'); (E / 'parsed/frontend.json').write_text(json.dumps(js, indent=1))
print('\n'.join(out))
