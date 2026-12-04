#!/usr/bin/env python3
import csv, glob, collections, sys
D = __import__('os').path.expandvars('$WORK/drand')
v = collections.defaultdict(list)
for f in sorted(glob.glob(D + '/results/bench-*.csv')):
    for r in csv.DictReader(open(f)):
        v[(r['backend'], r['method'], int(r['threads']), int(r['n']))].append(float(r['median_ms']))
def m(k): x = v[k]; return sum(x) / len(x)
def spread(k): x = v[k]; return (max(x) - min(x)) / (sum(x) / len(x)) * 100
sizes = sorted({k[3] for k in v}); out = []
maxsp = max(spread(k) for k in v)
out.append(f'# drand classic chain, Intel i3-1005G1 (turbo on, powersave), ABBA mean of 2 rounds per backend; max round-to-round spread {maxsp:.1f}%\n')
for T in (1, 4):
    out.append(f'## threads = {T}: microseconds per beacon (median call time / n)\n')
    out.append('| n | blst single | blst batch | blst samekey | opt single | opt batch | opt samekey | opt batch vs blst single | opt batch vs blst batch | opt batch vs blst samekey | opt samekey vs blst samekey |')
    out.append('|---:|' + '---:|' * 10)
    for n in sizes:
        g = {(b, me): m((b, me, T, n)) * 1e3 / n for b in ('blst', 'opt') for me in ('single', 'batch', 'samekey')}
        out.append(f"| {n} | " + ' | '.join(f"{g[(b, me)]:.0f}" for b in ('blst', 'opt') for me in ('single', 'batch', 'samekey')) +
                   f" | {g[('blst','single')]/g[('opt','batch')]:.2f}x | {g[('blst','batch')]/g[('opt','batch')]:.2f}x | {g[('blst','samekey')]/g[('opt','batch')]:.2f}x | {g[('blst','samekey')]/g[('opt','samekey')]:.2f}x |")
    out.append('')
# full-chain extrapolation (per-beacon cost at n=4096 is linear in practice)
R = 6623425
out.append(f'## Extrapolated verification time of the whole chain ({R:,} rounds, at the n=4096 per-beacon cost)\n')
out.append('| configuration | per beacon (us) | whole chain | one day of beacons (2,880) |')
out.append('|---|---:|---:|---:|')
for b, me, T, lab in [('blst','single',1,'blst per-beacon, 1 thread (drand status quo shape, faster library)'),('blst','single',4,'blst per-beacon, 4 threads'),
                      ('blst','batch',4,'blst RLC batch, 4 threads'),('blst','samekey',4,'blst same-key MSM, 4 threads'),
                      ('opt','single',4,'AVXPoS per-beacon, 4 threads'),('opt','batch',1,'AVXPoS RLC batch, 1 thread'),('opt','batch',4,'AVXPoS RLC batch, 4 threads'),('opt','samekey',4,'AVXPoS same-key, 4 threads')]:
    us = m((b, me, T, 4096)) * 1e3 / 4096; day = m((b, me, T, 2880))
    out.append(f'| {lab} | {us:.0f} | {us*R/1e6/60:.1f} min | {day:.0f} ms |')
open(D + '/results/tables.md', 'w').write('\n'.join(out) + '\n'); print('\n'.join(out))
