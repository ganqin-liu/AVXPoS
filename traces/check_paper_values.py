#!/usr/bin/env python3
"""Recompute every trace-based value of the paper from this directory and compare it with the printed value.

Run from anywhere:  python3 traces/check_paper_values.py
No raw trace is needed; the inputs are the per-slot, per-batch and per-episode files next to this script.
Each check prints PASS/FAIL with the recomputed value, the printed value and where the paper prints it.
"""
import csv
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
results = []


def j(*p):
    return json.load(open(os.path.join(HERE, *p)))


def check(where, what, got, printed, tol):
    ok = abs(got - printed) <= tol
    results.append(ok)
    print(f"{'PASS' if ok else 'FAIL'}  {where:<34} {what:<58} recomputed {got:>12.4g}  printed {printed:>10g}")


def wq(pairs, q):
    pairs = sorted(pairs)
    tot = sum(w for _, w in pairs)
    acc = 0
    for v, w in pairs:
        acc += w
        if acc >= q * tot:
            return v
    return float('nan')


# ---------------------------------------------------------------- live node (Sec. 2 and Sec. 7, tab:live-node)
LIVE = {  # window: slots, p50, p95, p99 (ms), share of the slot at p99 (%), batch-cap flushes
    'blst-default': (307, 567.7, 727.5, 877.2, 7.3, 0),
    'avxpos-default': (307, 234.8, 339.7, 370.6, 3.1, 0),
    'blst-all-subnets': (311, 1180.4, 3331.0, 6316.4, 52.6, 3560),
    'avxpos-all-subnets': (305, 765.1, 1250.3, 2301.5, 19.2, 32),
}
for w, (slots, p50, p95, p99, share, cap) in LIVE.items():
    s = j('live-node', w, 'summary.json')
    d = s['slots']['duration_ns']
    t = 'tab:live-node'
    check(t, f'{w}: slots', s['slots']['slots'], slots, 0)
    check(t, f'{w}: per-slot BLS time p50 (ms)', d['p50'] / 1e6, p50, 0.05)
    check(t, f'{w}: per-slot BLS time p95 (ms)', d['p95'] / 1e6, p95, 0.05)
    check(t, f'{w}: per-slot BLS time p99 (ms)', d['p99'] / 1e6, p99, 0.05)
    check(t, f'{w}: p99 share of the 12 s slot (%)', d['p99'] / 12e9 * 100, share, 0.05)
    check(t, f'{w}: batch-cap (limit) flushes', s['gossip']['flush_reasons'].get('limit', 0), cap, 0)
for w, vals in [('blst-default', (4.7, 6.1, 7.3)), ('blst-all-subnets', (9.8, 27.8, 52.6))]:
    d = j('live-node', w, 'summary.json')['slots']['duration_ns']
    for q, v in zip(('p50', 'p95', 'p99'), vals):
        check('Sec. 2 (share of the slot)', f'{w}: {q} share of the 12 s slot (%)', d[q] / 12e9 * 100, v, 0.05)
for w, v in [('blst-all-subnets', 445), ('avxpos-all-subnets', 252)]:
    s = j('live-node', w, 'summary.json')
    span = (s['last_time_unix_ns'] - s['first_time_unix_ns']) / 1e9
    check('Sec. 7 live node', f'{w}: total BLS time (s per hour)', s['slots']['total_duration_ns'] / 1e9 * 3600 / span, v, 0.5)
# verifier queue wait: each batch's median wait weighted by its message count
for w, (med, p99) in {'blst-default': (2.9, None), 'avxpos-default': (2.8, None),
                      'blst-all-subnets': (63.1, 1190.0), 'avxpos-all-subnets': (2.7, 24.6)}.items():
    pairs = []
    for r in csv.DictReader(open(os.path.join(HERE, 'live-node', w, 'gossip_batches.csv'))):
        pairs.append((int(r['queue_wait_p50_ns']) / 1e6, int(r['requests'])))
    check('Sec. 7 live node (queue)', f'{w}: weighted median queue wait (ms)', wq(pairs, .5), med, 0.05)
    if p99 is not None:
        check('Sec. 7 live node (queue)', f'{w}: weighted p99 queue wait (ms)', wq(pairs, .99), p99, 5 if p99 > 100 else 0.05)

# ------------------------------------------------- all-subnets mainnet trace (Sec. 2, App. tab:mainnet-batch-trace)
s = j('mainnet-batch-trace', 'blst-all-subnets', 'summary.json')
g = s['gossip']
t = 'tab:mainnet-batch-trace'
check(t, 'gossip batches', g['batches'], 280400, 0)
for q, v in zip(('p50', 'p95', 'p99', 'max'), (12, 85, 162, 1000)):
    check(t, f'batch size before deduplication {q}', g['before_dedup'][q], v, 0)
for q, v in zip(('p50', 'p95', 'p99', 'max'), (1, 3, 7, 83)):
    check(t, f'batch size after equal-message aggregation {q}', g['after_aggregation'][q], v, 0)
check(t, 'per-slot BLS time p50 (ms)', s['slots']['duration_ns']['p50'] / 1e6, 905.1, 0.05)
check(t, 'per-slot BLS time p95 (ms)', s['slots']['duration_ns']['p95'] / 1e6, 1176.7, 0.05)
check('App. mainnet trace (text)', 'batches ended by the 5 ms timer', g['flush_reasons']['timer'], 280396, 0)
check('App. mainnet trace (text)', 'FastAggregateVerify calls', s['apis']['fast_aggregate_verify']['calls'], 480, 0)
check('App. mainnet trace (text)', 'FastAggregateVerify median public keys', s['apis']['fast_aggregate_verify']['public_keys']['p50'], 510, 0)

# ------------------------------------------------------- six-hour all-subnets run (App. mainnet trace, last paragraph)
s = j('six-hour-all-subnets', 'blst', 'summary.json')
vms = s['apis']['verify_multiple_signatures']
check('App. mainnet trace (six hours)', 'pending-attestation batches', s['kinds']['pending_attestation_batch'], 1362, 0)
check('App. mainnet trace (six hours)', 'VMS calls with >= 128 inputs (none from gossip*)', vms['thresholds']['128']['calls'], 685, 0)
check('App. mainnet trace (six hours)', 'largest VMS call', vms['sizes']['max'], 21422, 0)
check('App. mainnet trace (six hours)', '*gossip after-aggregation max (< 128)', s['gossip']['after_aggregation']['max'], 68, 0)

# --------------------------------------------------- transient recovery (App. tab:pending-recovery-trace)
s = j('recovery', 'analysis', 'summary.json')
t = 'tab:pending-recovery-trace'
rows = [(7, 6, 4126, 23.70), (1, 1, 777, 15.06), (6, 5, 3886, 24.47), (10, 6, 4675, 27.15), (13, 7, 5396, 28.74)]
for i, (run, (calls, ge, inp, last)) in enumerate(zip(s['runs'], rows), 1):
    check(t, f'run {i}: VMS calls', run['calls'], calls, 0)
    check(t, f'run {i}: calls with >= 128 inputs', run['calls_ge_128'], ge, 0)
    check(t, f'run {i}: inputs', run['inputs'], inp, 0)
    check(t, f'run {i}: last call after release (s)', run['last_call_seconds'], last, 0.005)
a = s['aggregate']
for k, v in [('calls', 37), ('calls_ge_128', 25), ('inputs', 18860), ('size_p50', 771), ('size_p95', 780), ('size_max', 780)]:
    check(t + ' / text', f'all runs: {k}', a[k], v, 0)
check(t + ' / text', 'all runs: last call, earliest run (s)', a['last_call_min_seconds'], 15.06, 0.005)
check(t + ' / text', 'all runs: last call, latest run (s)', a['last_call_max_seconds'], 28.74, 0.005)

# ------------------------------------------------------------- checkpoint backfill (Sec. 7, tab:backfill-results)
def backfill(arm):
    rows = list(csv.DictReader(open(os.path.join(HERE, 'backfill', arm, 'batches.csv'))))
    valid = [r for r in rows if r['outcome'] == 'valid']
    per_block = sorted(int(r['duration_ns']) / int(r['blocks']) for r in valid)
    n = len(per_block)
    med = per_block[n // 2] if n % 2 else (per_block[n // 2 - 1] + per_block[n // 2]) / 2
    tot = sum(int(r['duration_ns']) for r in valid)
    blocks = sum(int(r['blocks']) for r in valid)
    tl = list(csv.DictReader(open(os.path.join(HERE, 'backfill', arm, 'timeline.tsv')), delimiter='\t'))[0]
    wall = int(tl['last_batch_unix']) - int(tl['first_batch_unix'])
    return len(valid), blocks, med / 1e3, tot / blocks / 1e3, tot / 1e9, wall


t = 'tab:backfill-results'
B = {}
for arm, (nb, blocks, med, mean, verify_s, wall) in [('blst', (101, 12890, 32.60, 34.07, 0.44, 6901)),
                                                    ('avxpos', (100, 12762, 17.40, 18.30, 0.23, 4245))]:
    B[arm] = backfill(arm)
    g_nb, g_blocks, g_med, g_mean, g_ver, g_wall = B[arm]
    check(t, f'{arm}: valid batches', g_nb, nb, 0)
    check(t, f'{arm}: blocks', g_blocks, blocks, 0)
    check(t, f'{arm}: median verifier cost per block (us)', g_med, med, 0.005)
    check(t, f'{arm}: mean verifier cost per block (us)', g_mean, mean, 0.005)
    check('Sec. 7 backfill completion', f'{arm}: total verification time (s)', g_ver, verify_s, 0.005)
    check('Sec. 7 backfill completion', f'{arm}: first to last batch (s)', g_wall, wall, 0)
check(t, 'median speedup', B['blst'][2] / B['avxpos'][2], 1.87, 0.005)
check(t, 'mean speedup', B['blst'][3] / B['avxpos'][3], 1.86, 0.005)

n_ok = sum(results)
print(f'\n{n_ok} of {len(results)} values reproduced')
sys.exit(0 if n_ok == len(results) else 1)
