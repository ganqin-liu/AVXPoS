#!/usr/bin/env python3
"""beacons.jsonl + chain-info.json -> DRND binary: 'DRND', u64 n, pk48, n x (u64 round, sig96, msg32).
msg = sha256(previous_signature || be64(round)) (drand pedersen-bls-chained). Checks chain linkage."""
import json, sys, hashlib, struct
info = json.load(open(sys.argv[1])); rows = [json.loads(l) for l in open(sys.argv[2])]
assert info["schemeID"] == "pedersen-bls-chained"
pk = bytes.fromhex(info["public_key"]); assert len(pk) == 48
links = 0
with open(sys.argv[3], "wb") as f:
    f.write(b"DRND" + struct.pack("<Q", len(rows)) + pk)
    for i, r in enumerate(rows):
        sig = bytes.fromhex(r["signature"]); prev = bytes.fromhex(r["previous_signature"])
        assert len(sig) == 96 and len(prev) == 96
        if i and rows[i-1]["round"] == r["round"] - 1: links += prev.hex() == rows[i-1]["signature"]
        f.write(struct.pack("<Q", r["round"]) + sig + hashlib.sha256(prev + struct.pack(">Q", r["round"])).digest())
print(f"{len(rows)} beacons, rounds {rows[0]['round']}..{rows[-1]['round']}, chain links {links}/{len(rows)-1}")
