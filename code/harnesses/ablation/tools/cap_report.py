#!/usr/bin/env python3
"""Worker-cap selection and validation on one host.

Reads the `capq` (quick calibration: count 1, 0.5 s) and `capx` (full: 5 x 3 s) phases from raw/runs.jsonl.
For every n: median ms of each arm in the full sweep; the oracle (fastest worker setting in the full sweep);
the calibrated choice (fastest setting in the quick sweep) and its regret against the oracle measured in the full
sweep; the regret of Prysm's default plan (`auto`); the width-one plan (every range one item) against blst.
Usage: cap_report.py <ablation dir>
"""
import json
import re
import statistics
import sys
from pathlib import Path

A = Path(sys.argv[1]); RAW = A / 'raw'
RX = re.compile(r'^Benchmark(VerifyMultipleSignatures_SmallBatches/n=(\d+)|VerifyMultipleSignatures_Attestations|'
                r'RealVerifyPath_BackendCompare/backend=\w+/MAV/n=(\d+))-\d+\s+\d+\s+([\d.]+) ns/op')
SETTINGS = ['w1', 'w2', 'w3', 'w4', 'wauto', 'wW1']


def load(phase):
    out = {}
    for line in open(RAW / 'runs.jsonl'):
        r = json.loads(line)
        if r.get('phase') != phase or r.get('kind') != 'go': continue
        arm = r['label'].split(':', 1)[1].replace('opt-', '')
        for l in open(r['log'], errors='replace'):
            m = RX.match(l.strip())
            if not m: continue
            n = int(m[2] or m[3] or 128)
            out.setdefault((arm, n), []).append(float(m[4]) / 1e6)
    return {k: statistics.median(v) for k, v in out.items()}


full, quick = load('capx'), load('capq')
ns = sorted({n for _, n in full})
print('#### Worker-cap selection on the i3 (GOMAXPROCS=4), median ms of 5 x 3 s; quick calibration = count 1, 0.5 s\n')
print('| n | blst | 1 worker | 2 | 3 | 4 | default (auto) | width-one plan | oracle | calibrated choice | calibrated regret | default regret | width-one plan vs blst |')
print('|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---:|---:|---:|')
worst_cal = worst_def = 0.0; wo = []
for n in ns:
    t = {s: full.get((s, n)) for s in SETTINGS}; b = full.get(('blst', n))
    cand = {s: v for s, v in t.items() if v is not None and s != 'wW1'}
    orc = min(cand, key=cand.get)
    qc = {s: quick.get((s, n)) for s in cand if quick.get((s, n)) is not None}
    cal = min(qc, key=qc.get) if qc else None
    rc = cand[cal] / cand[orc] - 1 if cal else float('nan'); rd = cand['wauto'] / cand[orc] - 1
    worst_cal = max(worst_cal, rc); worst_def = max(worst_def, rd)
    w1r = b / t['wW1'] if b and t['wW1'] else float('nan'); wo.append(w1r)
    f = lambda v: f'{v:.3f}' if v is not None else '-'
    print(f"| {n} | {f(b)} | {f(t['w1'])} | {f(t['w2'])} | {f(t['w3'])} | {f(t['w4'])} | {f(t['wauto'])} | {f(t['wW1'])} | "
          f"{orc} | {cal} | {100 * rc:.1f}% | {100 * rd:.1f}% | {w1r:.2f}x |")
print(f'\nWorst regret: calibrated choice {100 * worst_cal:.1f}%, default plan {100 * worst_def:.1f}%. '
      f'Width-one plan vs blst: {min(wo):.2f}-{max(wo):.2f}x.')
