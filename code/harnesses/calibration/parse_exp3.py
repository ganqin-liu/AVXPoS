"""Experiment 3 analysis: exhaustive sweep (ground truth), calibration quality over fresh processes, end-to-end policy.
usage: parse_exp3.py <exp3 dir> [sweep log] [--host TEXT] [--sweep-time SECONDS]  ->  <dir>/parsed/exp3.md and exp3.json
--host names the host and settings in the title (default: the CPU named in the sweep log).
Go appends #01, #02, ... to repeated sub-benchmark names; all repetitions of a name are pooled."""
import glob, json, os, re, statistics as st, sys
from collections import defaultdict
def option(name, default):
    if name not in sys.argv:
        return default
    i = sys.argv.index(name); v = sys.argv[i + 1]; del sys.argv[i:i + 2]
    return v

HOST = option('--host', None)
SWEEP_TIME = option('--sweep-time', '3')
D = sys.argv[1]; RAW = D + '/raw'; OUT = D + '/parsed'; os.makedirs(OUT, exist_ok=True)
SWEEP = sys.argv[2] if len(sys.argv) > 2 else RAW + '/sweep-opt.log'
LINE = re.compile(r'^(Benchmark\S+?)(?:#\d+)?(?:-\d+)?\s+\d+\s+([\d.]+) ns/op')

def bench(path):
    d = defaultdict(list)
    for l in open(path, errors='replace'):
        m = LINE.match(l.strip())
        if m:
            d[m.group(1)].append(float(m.group(2)))
    return d

# 1 sweep: name BenchmarkVMSWorkerSweep/n=N/{default,cap}/w=W/plan=P
sweep = defaultdict(dict)   # n -> plan -> {w, default, med, min, max}
for name, v in bench(SWEEP).items():
    m = re.match(r'BenchmarkVMSWorkerSweep/n=(\d+)/(default|cap)/w=(\d+)/plan=(\S+)', name)
    if not m:
        continue
    n, kind, w, plan = int(m[1]), m[2], int(m[3]), m[4]
    sweep[n][plan] = dict(w=w, default=(kind == 'default'), med=st.median(v), lo=min(v), hi=max(v), reps=len(v))

def plan_of(n, w):
    """plan label of worker cap w at size n, from the sweep entries (same split rule)."""
    for p, e in sweep[n].items():
        if e['w'] == w:
            return p
    return None

rows = []
for n in sorted(sweep):
    plans = sweep[n]
    dflt = next(p for p, e in plans.items() if e['default'])
    best = min(plans, key=lambda p: plans[p]['med'])
    rows.append(dict(n=n, default_plan=dflt, default_ns=plans[dflt]['med'], best_plan=best, best_w=plans[best]['w'],
                     best_ns=plans[best]['med'], default_regret=plans[dflt]['med'] / plans[best]['med'] - 1,
                     plans={p: e['med'] for p, e in plans.items()}))

# map every plan to the cap that produces it (default plan = default workers)
def plan_for_choice(n, w):
    if w == 0:
        return next(p for p, e in sweep[n].items() if e['default'])
    # the sweep names each distinct plan by its smallest cap; find the plan whose split equals cap w
    return split_label(n, w)

def mav_ceil(t):
    for c in (1, 2, 4, 8, 12, 16, 24):
        if t <= c:
            return c
    return (t + 7) // 8 * 8

def split_label(n, w):
    w = min(w, n)
    if w < 2:
        return 'single%d' % n
    size = mav_ceil((n + w - 1) // w)
    parts, s = [], 0
    while s < n:
        parts.append(str(min(size, n - s))); s += size
    return '+'.join(parts)

# 2 calibration runs
calib = []
for f in sorted(glob.glob(RAW + '/calib-*.json'), key=lambda x: int(re.search(r'calib-(\d+)', x)[1])):
    j = json.load(open(f))
    calib.append(j)
choice = defaultdict(list)  # n -> [plan label per run]
for j in calib:
    for e in j['entries']:
        choice[e['n']].append(plan_for_choice(e['n'], e['workers']))
for r in rows:
    ch = choice.get(r['n'], [])
    regrets = [r['plans'][p] / r['best_ns'] - 1 for p in ch if p in r['plans']]
    r['calib_choices'] = ch
    r['calib_agree'] = sum(p == r['best_plan'] for p in ch)
    r['calib_regret_max'] = max(regrets) if regrets else None
    r['calib_regret_mean'] = st.mean(regrets) if regrets else None
    r['calib_vs_default'] = [r['default_ns'] / r['plans'][p] for p in ch if p in r['plans']]

# 3 policy
pol = {}
for f in ('policy-opt.log', 'policy-blst.log'):
    if os.path.exists(RAW + '/' + f):
        for name, v in bench(RAW + '/' + f).items():
            m = re.search(r'backend=(\w+)/n=(\d+)/policy=(\w*)', name)
            if m:
                lab = 'blst' if m[1] == 'blst' else (m[3] or 'default')
                pol.setdefault(int(m[2]), {})[lab] = dict(med=st.median(v), lo=min(v), hi=max(v))

if HOST is None:
    HOST = next((l.split(':', 1)[1].strip() for l in open(SWEEP, errors='replace') if l.startswith('cpu:')), 'unknown host')
md = ['# Experiment 3: start-up worker calibration (%s)' % HOST, '']
md += ['## Exhaustive sweep (median of 5 x %s s, us) and calibration choices over %d fresh processes' % (SWEEP_TIME, len(calib)), '',
       '| n | default plan | default us | best plan | best us | default regret | calib: chose best | calib max regret | calib choices |',
       '|---:|---|---:|---|---:|---:|---:|---:|---|']
for r in rows:
    cr = r['calib_regret_max']
    md.append('| %d | %s | %.1f | %s | %.1f | %+.1f%% | %d/%d | %s | %s |' % (
        r['n'], r['default_plan'], r['default_ns'] / 1e3, r['best_plan'], r['best_ns'] / 1e3, 100 * r['default_regret'],
        r['calib_agree'], len(r['calib_choices']), '-' if cr is None else '%+.1f%%' % (100 * cr),
        ' '.join('%s:%d' % (p, r['calib_choices'].count(p)) for p in sorted(set(r['calib_choices'])))))
if calib:
    walls = [j['wall_ns'] / 1e9 for j in calib]; cpus = [j.get('cpu_seconds', 0) for j in calib]
    md += ['', 'Calibration cost per process: wall %.2f-%.2f s (median %.2f), CPU %.2f-%.2f s; setup (key generation) median %.3f s.' % (
        min(walls), max(walls), st.median(walls), min(cpus), max(cpus), st.median([j['setup_ns'] / 1e9 for j in calib]))]
    tables = [tuple(j['table']) for j in calib]
    md += ['Distinct tables over %d runs: %d.' % (len(tables), len(set(tables)))]
md += ['', '## End-to-end VerifyMultipleSignatures (median of 5 x 3 s, ms)', '',
       '| n | blst | opt default | opt calibrate | calibrate vs default | default vs blst | calibrate vs blst |', '|---:|---:|---:|---:|---:|---:|---:|']
for n in sorted(pol):
    p = pol[n]
    g = lambda k: p[k]['med'] / 1e6 if k in p else float('nan')
    md.append('| %d | %.3f | %.3f | %.3f | %.3fx | %.2fx | %.2fx |' % (n, g('blst'), g('default'), g('calibrate'),
              g('default') / g('calibrate'), g('blst') / g('default'), g('blst') / g('calibrate')))
open(OUT + '/exp3.md', 'w').write('\n'.join(md) + '\n')
json.dump(dict(sweep=rows, policy=pol, calib=[dict(table=j['table'], wall_ns=j['wall_ns'], cpu_seconds=j.get('cpu_seconds')) for j in calib]),
          open(OUT + '/exp3.json', 'w'), indent=1)
print('\n'.join(md))
