"""Compare calibration variants (raw/diag/ms*-w*-r*.json) against the exhaustive sweep (sweep log).
usage: diag_exp3.py <sweep-opt.log> <diag dir>"""
import glob, json, re, statistics as st, sys
from collections import defaultdict
LINE = re.compile(r'^(Benchmark\S+?)(?:-\d+)?\s+\d+\s+([\d.]+) ns/op')
sw = defaultdict(lambda: defaultdict(list)); dflt = {}
for l in open(sys.argv[1], errors='replace'):
    m = LINE.match(l.strip())
    if not m: continue
    k = re.match(r'BenchmarkVMSWorkerSweep/n=(\d+)/(default|cap)/w=(\d+)/plan=(\S+)', m[1])
    if k:
        n = int(k[1]); sw[n][k[4]].append(float(m[2]))
        if k[2] == 'default': dflt[n] = k[4]
med = {n: {p: st.median(v) for p, v in d.items()} for n, d in sw.items()}
def ceilw(t):
    for c in (1, 2, 4, 8, 12, 16, 24):
        if t <= c: return c
    return (t + 7) // 8 * 8
def label(n, w):
    if w == 0: return dflt[n]
    w = min(w, n)
    if w < 2: return 'single%d' % n
    size = ceilw((n + w - 1) // w); parts = []; s = 0
    while s < n: parts.append(str(min(size, n - s))); s += size
    return '+'.join(parts)
var = defaultdict(list)
for f in sorted(glob.glob(sys.argv[2] + '/*.json')):
    v = re.search(r'(ms[^/]*-w\d+)-r\d+\.json', f)[1]; j = json.load(open(f))
    regs = []
    for e in j['entries']:
        n = e['n']; best = min(med[n].values()); regs.append((n, med[n][label(n, e['workers'])] / best - 1, label(n, e['workers'])))
    var[v].append(dict(regs=regs, wall=j['wall_ns'] / 1e9))
print('| variant | runs | wall s | mean regret | max regret | sizes >3% (all runs) | default-plan regret mean |')
print('|---|---:|---:|---:|---:|---:|---:|')
for v, runs in var.items():
    allr = [r for x in runs for (_, r, _) in x['regs']]
    bad = sum(r > 0.03 for r in allr)
    dr = [med[n][dflt[n]] / min(med[n].values()) - 1 for (n, _, _) in runs[0]['regs']]
    print('| %s | %d | %.1f | %.2f%% | %.1f%% | %d/%d | %.2f%% |' % (v, len(runs), st.median(x['wall'] for x in runs), 100 * st.mean(allr), 100 * max(allr), bad, len(allr), 100 * st.mean(dr)))
for v, runs in var.items():
    print(v, ' '.join('n%d:%s' % (n, '/'.join(x['regs'][i][2] for x in runs)) for i, (n, _, _) in enumerate(runs[0]['regs'])))
