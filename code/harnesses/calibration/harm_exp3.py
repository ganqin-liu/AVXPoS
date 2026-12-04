"""Per-decision outcome of the calibration vs the sweep: improved / unchanged / worse than default (by sweep latency).
usage: harm_exp3.py <exp3 parse dir> [sweep log]"""
import json, sys
D = sys.argv[1]
sys.argv = [sys.argv[0], D] + sys.argv[2:]
import io, contextlib
buf = io.StringIO()
with contextlib.redirect_stdout(buf):
    exec(open(__import__('os').path.join(__import__('os').path.dirname(__import__('os').path.abspath(__file__)), 'parse_exp3.py')).read())
j = json.load(open(D + '/parsed/exp3.json'))
better = same = worse = 0; gains = []; losses = []
for r in j['sweep']:
    for p in r['calib_choices']:
        t = r['plans'][p]; d = r['default_ns']
        if p == r['default_plan']: same += 1
        elif t < d: better += 1; gains.append(d / t - 1)
        else: worse += 1; losses.append(t / d - 1)
tot = better + same + worse
print('decisions %d: better than default %d (gain median %.1f%%, max %.1f%%), default kept %d, worse %d (loss max %.1f%%)' % (
    tot, better, 100 * sorted(gains)[len(gains) // 2] if gains else 0, 100 * max(gains or [0]), same, worse, 100 * max(losses or [0])))
reg = [r['default_regret'] for r in j['sweep']]
print('sizes where default is >3%% off the optimum: %d of %d' % (sum(x > 0.03 for x in reg), len(reg)))
for r in j['sweep']:
    w = [p for p in r['calib_choices'] if p != r['default_plan'] and r['plans'][p] >= r['default_ns']]
    if w: print('  worse at n=%d: %s (%+.1f%%)' % (r['n'], w[0], 100 * (r['plans'][w[0]] / r['default_ns'] - 1)))
