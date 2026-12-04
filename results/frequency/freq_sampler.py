# Busy-weighted effective frequency sampler: every 100 ms read per-core MHz (/proc/cpuinfo, APERF/MPERF-based on x86)
# and per-core busy jiffies (/proc/stat); weight each core's MHz by its busy delta. Runs until SIGTERM, then prints
# the weighted mean (MHz) and sample counts. Output line: "EFFMHZ <mean> samples=<n> busy_jiffies=<b>".
import re, signal, sys, time
stop = False
def h(*_):
    global stop; stop = True
signal.signal(signal.SIGTERM, h)
def busy():
    out = {}
    for l in open('/proc/stat'):
        m = re.match(r'cpu(\d+) (.*)', l)
        if m:
            v = list(map(int, m.group(2).split()))
            out[int(m.group(1))] = sum(v) - v[3] - v[4]  # minus idle, iowait
    return out
def mhz():
    return [float(x) for x in re.findall(r'cpu MHz\s*:\s*([\d.]+)', open('/proc/cpuinfo').read())]
num = den = 0.0; n = 0
prev = busy()
while not stop:
    time.sleep(0.1)
    cur = busy(); f = mhz()
    for c in cur:
        d = cur[c] - prev.get(c, cur[c])
        if d > 0 and c < len(f):
            num += f[c] * d; den += d
    prev = cur; n += 1
print(f"EFFMHZ {num/den if den else 0:.1f} samples={n} busy_jiffies={den:.0f}", flush=True)
