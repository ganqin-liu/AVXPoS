#!/usr/bin/env python3
"""Parse experiment 1 raw logs into paper-ready tables (medians), with the submitted paper's values alongside.
Usage: python3 -I parse_exp1.py <exp1 dir>  -> writes <dir>/parsed/tables.md and tables.json"""
import json, re, statistics, sys
from pathlib import Path

E = Path(sys.argv[1]); RAW = E / 'raw'; OUT = E / 'parsed'; OUT.mkdir(exist_ok=True)
BENCH = re.compile(r'^(Benchmark\S+?)-\d+\s+\d+\s+([\d.]+) ns/op')


def runs(path):
    d = {}
    if not path.exists(): return d
    for line in path.read_text(errors='replace').splitlines():
        m = BENCH.match(line)
        if m: d.setdefault(m.group(1), []).append(float(m.group(2)) / 1e6)
    return d


def med(v): return statistics.median(v) if v else None
def f(x, p=3): return '–' if x is None else f'{x:.{p}f}'
def sp(a, b): return '–' if not a or not b else f'{a / b:.2f}x'


def key_size(k):
    m = re.search(r'n=(\d+)', k); return int(m.group(1)) if m else 0


out, js = [], {}

# ---------- C-level API ----------
def capi_parse(text):
    r = {}
    for name, lab in [('blst_core_verify_pk_in_g1', 'blst'), ('core_verify_pk_in_g1_v2', 'avx_submitted'),
                      ('core_verify_pk_in_g1_vec', 'liu'), ('opt_single_verify_pk_in_g1', 'opt')]:
        m = re.search(name + r' cycles = (\d+)', text)
        if m: r[('single', 1, lab)] = int(m.group(1))
    hdr = None
    for line in text.splitlines():
        if line.startswith('n, '): hdr = [h.strip() for h in line.split(',')[1:]]; continue
        m = re.match(r'^(\d+), (.*)$', line)
        if hdr and m:
            vals = re.findall(r'\((\d+)/item\)', m.group(2))
            for h, v in zip(hdr, vals):
                lab = {'blst_chk_n_mul_n_aggr_uncompress_commit': 'blst',
                       'pairing_chk_n_mul_n_aggr_pk_in_g1_vec_uncompress_commit': 'liu',
                       'mav_compressed_range_commit': 'avx_submitted', 'opt_vms8_accumulate_commit': 'opt'}[h]
                r[('agg', int(m.group(1)), lab)] = int(v)
    return r

cap = {}
for p in sorted(RAW.glob('capi-*-r*.log')):
    src = 'paperbin' if 'paperbin' in p.name else 'optbin'
    for (kind, n, lab), v in capi_parse(p.read_text()).items():
        cap.setdefault((kind, n, f'{lab}@{src}'), []).append(v)
if cap:
    PAPER = {('single', 1): (4131062, 2437399, 2361518), ('agg', 2): (2392586, 1571572, 1272421),
             ('agg', 3): (2322413, 1541623, 1234237), ('agg', 4): (2284104, 1526168, 972891),
             ('agg', 5): (2271267, 1517774, 1150768), ('agg', 6): (2258109, 1510886, 1036650),
             ('agg', 7): (2255190, 1508229, 938392), ('agg', 8): (2238449, 1533564, 820697)}
    out.append('## C-level API (cycles per verified item, turbo off, CPU 1; median of rounds)\n')
    out.append('| op | n | Scalar C (blst) | Liu et al. | submitted AVXPoS | opt | opt speedup vs scalar | opt vs submitted | blst in opt binary | paper scalar / Liu / AVXPoS |')
    out.append('|---|---:|---:|---:|---:|---:|---:|---:|---:|---|')
    for kind, n in [('single', 1)] + [('agg', n) for n in range(1, 9)]:
        g = lambda lab: med(cap.get((kind, n, lab), []))
        b, l, a, o, b2 = g('blst@paperbin'), g('liu@paperbin'), g('avx_submitted@paperbin'), g('opt@optbin'), g('blst@optbin')
        base = b if b else b2
        pr = PAPER.get((kind, n))
        out.append(f"| {'single verify' if kind == 'single' else 'aggregation'} | {n} | {f(b, 0)} | {f(l, 0)} | {f(a, 0)} | "
                   f"{f(o, 0)} | {sp(base, o)} | {sp(a, o)} | {f(b2, 0)} | {'/'.join(map(str, pr)) if pr else '–'} |")
        js[f'capi/{kind}/{n}'] = dict(blst=b, liu=l, submitted=a, opt=o, blst_optbin=b2,
                                      rounds=len(cap.get((kind, n, 'opt@optbin'), [])))
    out.append('')

# ---------- Prysm boundary ----------
def table(title, label, backends=('blst', 'opt'), paper=None):
    data = {be: runs(RAW / f'{label}-{be}.log') for be in backends}
    names = sorted({re.sub(r'backend=[a-z0-9]+/', '', k) for be in backends for k in data[be]},
                   key=lambda k: (re.sub(r'n=\d+.*', '', k), key_size(k)))
    if not names: return
    out.append(f'## {title}\n')
    out.append('| benchmark | blst ms | opt ms | blst/opt | reps | paper blst/avx |')
    out.append('|---|---:|---:|---:|---|---|')
    for nm in names:
        vals = {}
        for be in backends:
            cand = [v for k, v in data[be].items() if re.sub(r'backend=[a-z0-9]+/', '', k) == nm and
                    ('backend=' not in k or f'backend={be}/' in k)]
            vals[be] = cand[0] if cand else []
        b, o = med(vals['blst']), med(vals['opt'])
        short = nm.replace('Benchmark', '')
        pref = (paper or {}).get(short, '–')
        out.append(f"| {short} | {f(b)} | {f(o)} | {sp(b, o)} | {len(vals['blst'])}/{len(vals['opt'])} | {pref} |")
        js[f'{label}/{short}'] = dict(blst=b, opt=o, blst_reps=vals['blst'], opt_reps=vals['opt'])
    out.append('')

PAPER_SMALL = {f'VerifyMultipleSignatures_SmallBatches/n={n}': v for n, v in
               [(1, '1.649/1.078'), (2, '1.861/1.315'), (3, '2.327/1.615'), (4, '2.447/1.676'), (6, '3.547/1.776'),
                (8, '3.868/1.844'), (12, '5.325/2.502'), (16, '6.699/2.587'), (24, '10.400/4.003'), (32, '12.443/4.285')]}
table('Main paths, turbo ON (RealVerifyPath_BackendCompare, 5 x 3 s)', 'mainpaths')
table('Small VMS batches, turbo ON (5 x 3 s)', 'small', paper=PAPER_SMALL)
table('Main paths, turbo OFF', 'mainpaths-noturbo')
table('Small VMS batches, turbo OFF', 'small-noturbo')
table('Single worker (opt: PRYSM_AVX_BATCH_WORKERS=1, PRYSM_AVX_AFFINE_AGG_WORKERS=1), turbo ON', 'singleworker1')
table('Invalid-batch failure path, turbo ON', 'failurepath')

ws = []
for p in sorted(RAW.glob('workers-w*-opt.log'), key=lambda p: int(re.search(r'-w(\d+)-', p.name).group(1))):
    w = int(re.search(r'-w(\d+)-', p.name).group(1)); v = [x for k, x in runs(p).items()]
    if v: ws.append((w, med(v[0]), len(v[0])))
if ws:
    out.append('## FAV n=512 worker sensitivity, opt (PRYSM_AVX_AFFINE_AGG_WORKERS = w; 5 x 1 s, turbo ON)\n')
    out.append('| w | ms | reps |'); out.append('|---:|---:|---:|')
    for w, m, r in ws: out.append(f'| {w} | {f(m)} | {r} |'); js[f'workers/{w}'] = m
    out.append('')

(OUT / 'tables.md').write_text('\n'.join(out) + '\n')
(OUT / 'tables.json').write_text(json.dumps(js, indent=1, default=str))
print('\n'.join(out))
