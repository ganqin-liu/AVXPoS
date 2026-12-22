"""Tables of the gossip-load comparison with bisection of failed batches.

Usage: bisection_pivot.py <root>, where <root> holds <pass>/<variant>/analysis/summary.csv
(results/gossip-load/bisection/)."""
import csv, sys, os, collections
R = sys.argv[1]
rows = {}
bad = []
undrained = []
for p in ("r1", "r2", "hi"):
    for v in ("base", "b25", "b2"):
        f = os.path.join(R, p, v, "analysis", "summary.csv")
        for r in csv.DictReader(open(f)):
            key = (v, r["backend"], r["ratio"], r["position"])
            rows.setdefault(key, {})[p] = r
            if r["invalid_accepted"] != "0" or r["valid_rejected"] != "0" or r["test_pass"] != "True":
                bad.append((p, v, r["backend"], r["cell"], r["invalid_accepted"], r["valid_rejected"], r["test_pass"]))
            if r["items_unassigned"] != "0":
                undrained.append((p, v, r["backend"], r["cell"], r["items_unassigned"]))
            if r["backend_dir"] != r["backend"]:
                bad.append(("backend mismatch", p, v, r["backend"], r["backend_dir"]))
print("correctness problems:", bad if bad else "none")
print("queue not drained within the window (items_unassigned > 0; lower bounds):", "" if undrained else "none")
for u in undrained:
    print("  " + " ".join(u))
def g(r, k):
    try: return float(r[k])
    except: return float("nan")
order = [("0","random"),("0.001","random"),("0.001","clustered"),("0.01","random"),("0.01","clustered"),("0.1","random"),("0.1","clustered")]
for metric in ("lat_valid_p99_ms", "lat_valid_p50_ms", "drain_ms_after_send_end", "effective_rate"):
    print(f"\n## {metric}: r1 / r2 @2400 | hi @12000")
    print("| cell | " + " | ".join(f"{v}-{b}" for v in ("base","b25","b2") for b in ("blst","opt")) + " |")
    for (ra, po) in order:
        cells = []
        for v in ("base","b25","b2"):
            for b in ("blst","opt"):
                d = rows.get((v,b,ra,po), {})
                cells.append("/".join(f"{g(d[p],metric):.4g}" if p in d else "-" for p in ("r1","r2")) + " | " + (f"{g(d['hi'],metric):.4g}" if 'hi' in d else "-"))
        print(f"| {ra} {po} | " + " | ".join(cells) + " |")
