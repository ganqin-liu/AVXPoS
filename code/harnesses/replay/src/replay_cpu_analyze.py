#!/usr/bin/env python3
"""Per-repetition CPU / wall / tail / RSS for the replay CPU re-run (see run_replay_cpu.sh)."""
import csv, json, sys, glob, os, random, statistics as st
out = sys.argv[1]
def q(v, p):
    v = sorted(v); k = (len(v) - 1) * p; f = int(k); c = min(f + 1, len(v) - 1); return v[f] + (v[c] - v[f]) * (k - f)
def boot(v, n=4000):
    random.seed(1); m = [st.median(random.choices(v, k=len(v))) for _ in range(n)]; return q(m, .025), q(m, .975)
reps = {}   # backend -> list of per-rep dicts
for d in sorted(glob.glob(out + '/i3-*')):
    label = os.path.basename(d)[3:]; be = label.rsplit('-', 1)[0]
    cpu = [r for r in csv.reader(open(f'{out}/cpu-{label}.csv'))][1:]
    cpu = [(float(r[0]), float(r[1]), int(r[2]) if len(r) > 2 and r[2] else 0, int(r[3]) if len(r) > 3 and r[3] else 0) for r in cpu if len(r) >= 2]
    def cpu_at(t):   # linear interpolation of cumulative CPU at time t
        prev = cpu[0]
        for c in cpu:
            if c[0] >= t:
                if c[0] == prev[0]: return c[1]
                return prev[1] + (c[1] - prev[1]) * (t - prev[0]) / (c[0] - prev[0])
            prev = c
        return cpu[-1][1]
    recs = [json.loads(l) for l in open(d + '/records.jsonl') if '"kind":"block"' in l]
    hwm = max(c[3] for c in cpu) if cpu else 0
    for rep in sorted({r['rep'] for r in recs}):
        meas = [r for r in recs if r['rep'] == rep and not r.get('tampered') and r.get('accepted') and r.get('index', 0) >= 0]
        meas = [r for r in meas if not r.get('warmup')]
        if not meas: continue
        t0 = min(r['start_unix_ns'] for r in meas) / 1e9; t1 = max(r['end_unix_ns'] for r in meas) / 1e9
        tot = [r['total_ns'] / 1e6 for r in meas]
        reps.setdefault(be, []).append(dict(label=label, rep=rep, n=len(meas), wall_s=t1 - t0, cpu_s=cpu_at(t1) - cpu_at(t0),
             p50=q(tot, .5), p95=q(tot, .95), p99=q(tot, .99), import_sum_s=sum(tot) / 1e3, hwm_mb=hwm / 1024))
print('# Replay CPU re-run: per-repetition metrics (measured blocks only; run-level medians with 95% bootstrap CI)\n')
print('| backend | reps | blocks/rep | process CPU per block (ms) | CPU / wall | completion of measured blocks (s) | import p50 / p95 / p99 (ms) | peak RSS (MB) |')
print('|---|---:|---:|---|---:|---|---|---:|')
agg = {}
for be in ('blst', 'opt'):
    R = reps.get(be, [])
    if not R: continue
    cpb = [r['cpu_s'] * 1e3 / r['n'] for r in R]; comp = [r['wall_s'] for r in R]
    agg[be] = dict(cpb=st.median(cpb), comp=st.median(comp), p50=st.median(r['p50'] for r in R), p95=st.median(r['p95'] for r in R), p99=st.median(r['p99'] for r in R))
    lo, hi = boot(cpb); clo, chi = boot(comp)
    print(f"| {be} | {len(R)} | {R[0]['n']} | {agg[be]['cpb']:.1f} [{lo:.1f}, {hi:.1f}] | {st.median(r['cpu_s']/r['wall_s'] for r in R):.2f} | {agg[be]['comp']:.1f} [{clo:.1f}, {chi:.1f}] | {agg[be]['p50']:.1f} / {agg[be]['p95']:.1f} / {agg[be]['p99']:.1f} | {max(r['hwm_mb'] for r in R):.0f} |")
if len(agg) == 2:
    b, a = agg['blst'], agg['opt']
    print(f"\nblst/opt: CPU per block {b['cpb']/a['cpb']:.2f}x, completion {b['comp']/a['comp']:.2f}x, p50 {b['p50']/a['p50']:.2f}x, p95 {b['p95']/a['p95']:.2f}x, p99 {b['p99']/a['p99']:.2f}x")
print('\nPer repetition:'); [print(f"  {r['label']} rep{r['rep']}: cpu/block {r['cpu_s']*1e3/r['n']:.1f} ms, wall {r['wall_s']:.1f} s, p50 {r['p50']:.1f}, p99 {r['p99']:.1f}") for be in reps for r in reps[be]]
