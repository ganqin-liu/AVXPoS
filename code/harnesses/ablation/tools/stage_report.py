#!/usr/bin/env python3
"""Per-stage native cost of one VMS call from ablwrap ABL_STAGE_TIMING snapshots.

Usage: stage_report.py SNAPSHOT_FILE [--nsop NS] [--label L] [--json OUT]
  SNAPSHOT_FILE : the ABL_STAGE_OUT file of ONE stagewrap run (one n, one mode)
  --nsop        : the run's benchmark ns/op (wall); enables the 'outside native' row

Deltas are taken between the first and the last snapshot, so warm-up calls before
the first snapshot are excluded.  Ticks are TSC ticks; they are converted with the
TSC rate measured between the two snapshots (CLOCK_MONOTONIC_RAW).
'CPU' rows sum over worker threads; 'wall phase' rows are per-call intervals of
the serial VMS call (first context init -> first range start -> last range end
-> final verify start -> end).
"""
import argparse
import json
import sys

STAGES = [
    ("decompression (G2 signatures)", "acc", ["avxpos4_p2s_uncompress_batch8_v8x", "avxpos4_p2s_uncompress_batch4_v4x",
                                              "avxpos4_p2s_uncompress_batch2_v2x", "blst_p2_uncompress"]),
    ("subgroup check (G2 signatures)", "acc", ["avxpos4_p2_affines_groupcheck_batch8", "avxpos4_p2_affines_groupcheck_batch4",
                                               "avxpos4_p2_affines_groupcheck_batch2", "avxpos4_p2_affine_groupcheck1_compat"]),
    ("subgroup check (G1 keys; expected 0: pk_grpchk=0)", "acc", ["avxpos4_p1_affines_groupcheck_batch8",
        "avxpos4_p1_affines_groupcheck_batch4", "avxpos4_p1_affines_groupcheck_batch2", "avxpos4_p1_affine_groupcheck1_compat"]),
    ("hash-to-curve (G2)", "acc", ["avxpos4_hash_to_g2_8x", "avxpos4_hash_to_g2_4x", "avxpos4_hash_to_g2_2x", "avxpos4_hash_to_g2_1x"]),
    ("hash point normalization (batch to affine)", "acc", ["blst_p2s_to_affine", "blst_p2_to_affine"]),
    ("scalar mult G2 signatures (+ lane sum)", "acc", ["avxpos4_p2_affine_pmul_sum8", "avxpos4_p2_affine_pmul_sum4",
                                                       "avxpos4_p2_affine_pmul_sum2", "avxpos4_p2_affine_pmul1_compat",
                                                       "avxpos4_p2_affine_pmul8"]),
    ("scalar mult G1 keys", "acc", ["avxpos4_p1_affine_pmul8", "avxpos4_p1_affine_pmul4", "avxpos4_p1_affine_pmul2",
                                    "avxpos4_p1_affine_pmul1_compat"]),
    ("G1 normalization (batch to affine)", "acc", ["blst_p1s_to_affine", "blst_p1_to_affine"]),
    ("Miller loops (range terms)", "acc", ["avxpos4_miller_loop_n"]),
    ("GT accumulation into context", "acc", ["avxpos4_fp12_mul"]),
    ("BLST per-item aggregate (blst mode only)", "acc", ["blst_pairing_chk_n_mul_n_aggr_pk_in_g1"]),
    ("final verify: signature-term Miller", "fin", ["avxpos4_miller_loop_1"]),
    ("final verify: GT combine + final exponentiation", "fin", ["avxpos4_fp12_finalverify", "blst_pairing_finalverify"]),
    ("final verify: aggregate signature to affine", "fin", ["blst_p2_to_affine"]),
    ("commit (BLST, blst mode)", "commit", ["blst_pairing_commit"]),
    ("blst backend: decompression", "none", ["blst_p2_uncompress"]),
    ("blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller)", "none",
     ["blst_pairing_chk_n_mul_n_aggr_pk_in_g1"]),
    ("blst backend: commit (Miller of buffered pairs)", "none", ["blst_pairing_commit"]),
    ("blst backend: final verify", "none", ["blst_pairing_finalverify"]),
    ("context init (blst_pairing_init; malloc not included)", "none", ["blst_pairing_init"]),
    ("context merge (blst_pairing_merge)", "none", ["blst_pairing_merge"]),
]


def load(path):
    hdr, snaps = None, []
    for line in open(path, errors="replace"):
        line = line.rstrip("\n")
        if line.startswith("ABLHDR,"):
            hdr = line.split(",")[1:]
        elif line.startswith("ABLSNAP,"):
            snaps.append(line.split(",")[1:])
    if not hdr or len(snaps) < 2:
        sys.exit(f"{path}: need a header and >= 2 snapshots (got {len(snaps)})")
    mode = snaps[-1][0]
    rows = [dict(zip(hdr[1:], map(int, s[1:]))) for s in snaps]
    return mode, rows[0], rows[-1]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("snapshot"); ap.add_argument("--nsop", type=float); ap.add_argument("--label", default="")
    ap.add_argument("--json")
    a = ap.parse_args()
    mode, s0, s1 = load(a.snapshot)
    d = {k: s1[k] - s0[k] for k in s1}
    calls = d["verifies"]
    if calls <= 0:
        sys.exit("no verifications between snapshots")
    tpn = d["tsc"] / d["mono_ns"]                      # TSC ticks per ns
    us = lambda ticks: ticks / tpn / 1e3 / calls        # per-call microseconds
    out = dict(label=a.label, mode=mode, verifies=calls, tsc_mhz=1e3 * tpn, rows=[], phases={})
    print(f"## {a.label or a.snapshot}: native stages per VMS call (mode={mode}, calls={calls}, TSC {1e3*tpn:.1f} MHz)\n")
    print("| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |")
    print("|---|---|---:|---:|---:|")
    # Native total: the three opt entry points plus every top-level stage called
    # from no entry point (context init/merge; the whole blst backend).
    native = d["acc_ticks"] + d["commit_ticks"] + d["fin_ticks"] + \
        sum(v for k, v in d.items() if k.endswith("@none_ticks"))
    acc_stage = fin_stage = 0
    for name, ctx, syms in STAGES:
        t = sum(d.get(f"{s}@{ctx}_ticks", 0) for s in syms)
        c = sum(d.get(f"{s}@{ctx}_calls", 0) for s in syms)
        if ctx == "acc":
            acc_stage += t
        if ctx == "fin":
            fin_stage += t
        out["rows"].append(dict(stage=name, ctx=ctx, calls=c / calls, us=us(t)))
        print(f"| {name} | {ctx} | {c/calls:.2f} | {us(t):.1f} | {100*t/native if native else 0:.1f}% |")
    glue_acc = d["acc_ticks"] - acc_stage
    glue_fin = d["fin_ticks"] - fin_stage
    for name, t, c in (("range glue (padding, copies, Jacobian adds, loop)", glue_acc, d["acc_calls"]),
                       ("final-verify glue", glue_fin, d["fin_calls"]),
                       ("commit total (outer)", d["commit_ticks"], d["commit_calls"])):
        out["rows"].append(dict(stage=name, ctx="derived", calls=c / calls, us=us(t)))
        print(f"| {name} | derived | {c/calls:.2f} | {us(t):.1f} | {100*t/native if native else 0:.1f}% |")
    print(f"| range kernel total (avxpos4_vms8_accumulate) | outer | {d['acc_calls']/calls:.2f} | {us(d['acc_ticks']):.1f} | "
          f"{100*d['acc_ticks']/native if native else 0:.1f}% |")
    print(f"| native total (entry points + top-level calls outside them) | - | - | {us(native):.1f} | 100% |")
    print(f"\nitems per range call: {d['acc_items']/max(d['acc_calls'],1):.2f}; nested stage calls (inside other stages) are excluded.\n")
    nested = sorted(((k.split('@')[0], v) for k, v in d.items() if k.endswith('@nested_ticks') and v), key=lambda kv: -kv[1])
    if nested:
        print("nested (already inside a parent stage): " + ", ".join(f"{k} {us(v):.1f} us" for k, v in nested[:8]) + "\n")
    if d.get("ph_calls", 0) > 0:
        pc = d["ph_calls"]
        ph = {k: d[k] / tpn / 1e3 / pc for k in ("ph0_init_to_acc", "ph1_acc_span", "ph2_acc_to_fin", "ph3_fin")}
        out["phases"] = ph
        inside = sum(ph.values())
        print("| wall phase of one VMS call | us |\n|---|---:|")
        print(f"| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | {ph['ph0_init_to_acc']:.1f} |")
        print(f"| range phase (first range start -> last range end; parallel workers) | {ph['ph1_acc_span']:.1f} |")
        print(f"| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | {ph['ph2_acc_to_fin']:.1f} |")
        print(f"| final verify | {ph['ph3_fin']:.1f} |")
        print(f"| native window total | {inside:.1f} |")
        if a.nsop:
            print(f"| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | {a.nsop/1e3 - inside:.1f} |")
            print(f"| benchmark wall ns/op (this instrumented run) | {a.nsop/1e3:.1f} |")
        print()
    if a.json:
        json.dump(out, open(a.json, "w"), indent=1)


if __name__ == "__main__":
    main()
