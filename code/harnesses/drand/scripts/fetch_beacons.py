#!/usr/bin/env python3
"""Fetch consecutive drand beacons of the League of Entropy classic chain (pedersen-bls-chained).
Usage: fetch_beacons.py FIRST_ROUND COUNT OUT.jsonl   (read-only HTTP GETs against the public relays)."""
import json, sys, time, urllib.request, concurrent.futures as cf
CHAIN = "8990e7a9aaed2ffed73dbd7092123d6f289930540d7651336225dc172e51b2ce"
RELAYS = ["https://api.drand.sh", "https://api2.drand.sh", "https://api3.drand.sh", "https://drand.cloudflare.com"]
first, count, out = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]
def get(r):
    for attempt in range(12):
        url = f"{RELAYS[(r + attempt) % len(RELAYS)]}/{CHAIN}/public/{r}"
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "research-bench"}), timeout=15) as f:
                d = json.load(f)
            assert d["round"] == r and len(d["signature"]) == 192 and len(d["previous_signature"]) == 192
            return {"round": r, "signature": d["signature"], "previous_signature": d["previous_signature"], "relay": url.split('/')[2]}
        except Exception as e:
            time.sleep(min(2 ** attempt, 20))
    raise SystemExit(f"round {r} failed")
rows = {}
with cf.ThreadPoolExecutor(8) as ex:
    for i, row in enumerate(ex.map(get, range(first, first + count))):
        rows[row["round"]] = row
        if (i + 1) % 512 == 0: print(f"{i+1}/{count}", flush=True)
with open(out, "w") as f:
    for r in range(first, first + count): f.write(json.dumps(rows[r]) + "\n")
links = sum(rows[r]["previous_signature"] == rows[r - 1]["signature"] for r in range(first + 1, first + count))
print(f"wrote {count} beacons to {out}; chain links ok {links}/{count-1}")
