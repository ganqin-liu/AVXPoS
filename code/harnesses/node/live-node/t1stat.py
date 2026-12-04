import json, sys
D = sys.argv[1]
def dc(v):
    if isinstance(v, dict): return sum(dc(x) for x in v.values())
    return v if isinstance(v, (int, float)) else 0
for run, cs in [("revision-t1-opt-20261114T091946Z", ["opt-default", "opt-all-subnets"]), ("revision-t1-opt-zd-20261116T024538Z", ["opt-default-window", "opt-all-subnets"])]:
    for c in cs:
        d = json.load(open(f"{D}/{run}/analysis/{c}/summary.json"))
        span = (d["last_time_unix_ns"] - d["first_time_unix_ns"]) / 1e9
        req = dc(d["gossip"]["description_counts"]) / span
        bls = d["slots"]["total_duration_ns"] / 1e9 * 3600 / span
        fl = d["gossip"]["flush_reasons"].get("limit", 0)
        print(run[:24], c, f"span={span:.0f} req/s={req:.0f} BLS_s/h={bls:.1f} limit={fl}")
