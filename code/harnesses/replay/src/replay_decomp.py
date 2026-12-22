#!/usr/bin/env python3
"""Per-block decomposition of the replay (2026-12-22 experiment).
usage: replay_decomp.py OUTDIR label=RESULTDIR [...]   (RESULTDIR holds records.jsonl and trace.jsonl)
For every measured, untampered block: import time (total_ns), state transition (stages_ns), the summed duration of
the traced verification APIs (kind bls_api) and of the other BLS operations (kind bls_aux), each attributed to the
block whose window contains the call's start, as in analyze_replay.py. Means are additive, so the mean difference
between two arms splits into verification APIs + other BLS operations + remainder."""
import bisect, collections, json, os, statistics as st, sys

def events(path):
    out = collections.defaultdict(list)
    for line in open(path):
        e = json.loads(line)
        if e.get('kind') in ('bls_api', 'bls_aux'):
            d = e.get('duration_ns', 0)
            out[e['kind']].append((e['time_unix_ns'] - d, d, e.get('api', '')))
    for v in out.values():
        v.sort()
    return out

def arm(d):
    recs = [json.loads(l) for l in open(os.path.join(d, 'records.jsonl'))]
    blocks = [r for r in recs if r.get('kind') == 'block' and not r.get('tampered')]
    ev = events(os.path.join(d, 'trace.jsonl'))
    starts = {k: [x[0] for x in v] for k, v in ev.items()}
    rows = []
    for b in blocks:
        row = dict(total=b['total_ns'], st=(b.get('stages_ns') or {}).get('state_transition', 0), epoch=b.get('epoch_boundary', False))
        for k in ('bls_api', 'bls_aux'):
            lo = bisect.bisect_left(starts.get(k, []), b['start_unix_ns']); hi = bisect.bisect_right(starts.get(k, []), b['end_unix_ns'])
            sel = ev.get(k, [])[lo:hi]
            row[k] = sum(x[1] for x in sel)
            if k == 'bls_aux':
                row['aux_by_api'] = collections.Counter()
                for x in sel: row['aux_by_api'][x[2]] += x[1]
                row['aux_calls'] = collections.Counter(x[2] for x in sel)
        rows.append(row)
    return rows

def summary(rows):
    ms = lambda v: v / 1e6
    s = {}
    for k in ('total', 'st', 'bls_api', 'bls_aux'):
        v = [r[k] for r in rows]
        s[k] = dict(p50=ms(st.median(v)), mean=ms(st.fmean(v)))
    apis = collections.Counter(); calls = collections.Counter()
    for r in rows: apis.update(r['aux_by_api']); calls.update(r['aux_calls'])
    s['aux_mean_by_api'] = {a: ms(t / len(rows)) for a, t in apis.most_common()}
    s['aux_calls_per_block'] = {a: c / len(rows) for a, c in calls.most_common()}
    s['blocks'] = len(rows)
    return s

def main():
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    arms = dict(a.split('=', 1) for a in sys.argv[2:])
    data = {l: arm(d) for l, d in arms.items()}
    pooled = collections.defaultdict(list)
    for l, rows in data.items(): pooled[l.split('-')[0]].extend(rows)
    res = {'per_run': {l: summary(r) for l, r in data.items()}, 'pooled': {}}
    for sel in ('all', 'non_epoch'):
        res['pooled'][sel] = {b: summary([r for r in rows if sel == 'all' or not r['epoch']]) for b, rows in pooled.items()}
    json.dump(res, open(os.path.join(out, 'decomp.json'), 'w'), indent=1)
    L = ['# Replay decomposition (ms per block)', '']
    for sel in ('all', 'non_epoch'):
        P = res['pooled'][sel]
        L += [f'## {sel} blocks', '', '| arm | blocks | import p50 | import mean | state transition p50 | mean | verification APIs mean | other BLS ops mean |', '|---|---:|---:|---:|---:|---:|---:|---:|']
        for b, s in P.items():
            L.append(f"| {b} | {s['blocks']} | {s['total']['p50']:.1f} | {s['total']['mean']:.1f} | {s['st']['p50']:.1f} | {s['st']['mean']:.1f} | {s['bls_api']['mean']:.2f} | {s['bls_aux']['mean']:.2f} |")
        if 'blst' in P and 'opt' in P:
            d = {k: P['blst'][k]['mean'] - P['opt'][k]['mean'] for k in ('total', 'st', 'bls_api', 'bls_aux')}
            L += ['', f"blst - opt, means: import {d['total']:.2f} = verification APIs {d['bls_api']:.2f} + other BLS ops {d['bls_aux']:.2f} + remainder {d['total']-d['bls_api']-d['bls_aux']:.2f}; state transition {d['st']:.2f}"]
        if 'aux' in P and 'opt' in P:
            d = {k: P['aux'][k]['mean'] - P['opt'][k]['mean'] for k in ('total', 'st', 'bls_api', 'bls_aux')}
            L += [f"aux - opt, means: import {d['total']:.2f}, state transition {d['st']:.2f}, verification APIs {d['bls_api']:.2f}, other BLS ops {d['bls_aux']:.2f}; p50 import {P['aux']['total']['p50']-P['opt']['total']['p50']:.2f}"]
        L += ['', 'Other BLS operations, mean ms per block by API: ' + '; '.join(f"{b}: " + ', '.join(f'{a} {t:.2f}' for a, t in s['aux_mean_by_api'].items()) for b, s in P.items()), '']
        L += ['Calls per block: ' + '; '.join(f"{b}: " + ', '.join(f'{a} {c:.1f}' for a, c in s['aux_calls_per_block'].items()) for b, s in P.items()), '']
    L += ['## per run', '', '| run | import p50 | state transition p50 | verification APIs mean | other BLS ops mean |', '|---|---:|---:|---:|---:|']
    for l, s in res['per_run'].items():
        L.append(f"| {l} | {s['total']['p50']:.1f} | {s['st']['p50']:.1f} | {s['bls_api']['mean']:.2f} | {s['bls_aux']['mean']:.2f} |")
    open(os.path.join(out, 'decomp.md'), 'w').write('\n'.join(L) + '\n'); print('\n'.join(L))

main()
