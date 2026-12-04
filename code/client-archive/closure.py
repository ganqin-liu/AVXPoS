import subprocess, sys
# usage: closure.py <dir with extracted opt-only members> <members list> <adapter archive> <seed symbols...>
d, lst, adapter = sys.argv[1], sys.argv[2], sys.argv[3]
seeds = sys.argv[4:]
members = [l.strip() for l in open(lst) if l.strip()]
defs, undefs = {}, {}
for m in members:
    out = subprocess.run(['nm', d + '/' + m], capture_output=True, text=True).stdout
    D, U = set(), set()
    for line in out.splitlines():
        p = line.split()
        if len(p) == 3 and p[1] in 'TDBRWVG': D.add(p[2])
        elif len(p) == 2 and p[0] == 'U': U.add(p[1])
    defs[m], undefs[m] = D, U
out = subprocess.run(['nm', '--defined-only', adapter], capture_output=True, text=True).stdout
adapter_defs = {l.split()[2] for l in out.splitlines() if len(l.split()) == 3 and l.split()[1] in 'TDBRWVG'}
sym2m = {}
for m in members:
    for s in defs[m]: sym2m.setdefault(s, m)
need, pulled, ext = list(seeds), [], set()
seen = set()
while need:
    s = need.pop()
    if s in seen: continue
    seen.add(s)
    m = sym2m.get(s)
    if m is None:
        ext.add(s); continue
    if m in pulled: continue
    pulled.append(m)
    need.extend(undefs[m])
print('pulled', len(pulled), ' '.join(sorted(pulled)))
print('external-from-adapter', ' '.join(sorted(ext & adapter_defs)))
print('external-other', ' '.join(sorted(ext - adapter_defs)))
