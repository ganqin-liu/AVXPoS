#!/usr/bin/env python3
"""Build the tables of ablation/REPORT.md from the parsed results.

Inputs (all produced by run_ablation.sh / parse_bench.py / stage_report.py / pprof_buckets.py):
  results/tables.json             medians, reps, CV of every (phase, label, n) cell
  raw/stages/S_*.json             per-stage native CPU (rdtsc) and wall phases per VMS call
  prof/cpu-*.buckets.json         pprof CPU buckets (Go-side costs)
  raw/runs.jsonl + raw/*/*.cond   run manifest and run conditions
Output: markdown on stdout.  Never fabricates: a missing cell prints '-'.

Arms (labels as in B-Q3_C-Q3_ablation/README.md):
  X ELF (prysm-blst-ablwrap.test, link-time --wrap, one binary):
    X1 Prysm/blst backend; X4 adapter + plain BLST per item (no SIMD);
    X2p adapter + opt width-one kernels on the same ranges/contexts; X3 adapter + full opt (native).
  production ELF (prysm-blst-production.test): A1 blst, A3 opt, A2e opt on n one-item ranges,
    A2z opt on the 32-range (Zen 5) plan, A3d drift repeat, A3avx/A2e48/A2z48 = avx (paper) backend.
"""
import glob
import json
import math
import os
import re
import statistics
from pathlib import Path

ROOT = Path(__import__('os').path.expandvars("$WORK/ablation"))
SIZES = (1, 3, 4, 6, 8, 16, 32, 128, 1000)
CGO_NOOP_NS = None

T = json.load(open(ROOT / "results/tables.json"))["cells"]


def cell(phase, label_prefix, n, key="api"):
    for k, s in T.items():
        ph, lb, kk, nn = k.split("|")
        if ph == phase and kk == key and nn == str(n) and lb.split(":")[0] == label_prefix and s:
            return s
    return None


def med(phase, arm, n, key="api"):
    s = cell(phase, arm, n, key)
    return s["median"] if s else None


def ms(x, d=3):
    return "-" if x is None else f"{x/1e6:.{d}f}"


def r(x, y, d=3):
    return f"{x/y:.{d}f}" if x and y else "-"


def cvs(phase, arm, sizes=SIZES):
    v = [cell(phase, arm, n) for n in sizes]
    v = [s["cv"] for s in v if s]
    return max(v) if v else None


def pct(x, d=0):
    return "-" if x is None else f"{100*x:.{d}f}%"


def out(*a):
    print(*a)


# ------------------------------------------------------------------ A: ablation
def ablation_table(ph_env, ph_wrap, title):
    out(f"#### {title}\n")
    out("| n | blst (X1) | adapter + scalar BLST (X4) | adapter + width-one opt (X2p) | adapter + full opt (X3) | "
        "blst / full (X1/X3) | prod ELF blst (A1) | prod ELF opt (A3) | A1/A3 |")
    out("|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    for n in SIZES:
        x1, x4, x2, x3 = (med(ph_wrap, a, n) for a in ("X1", "X4", "X2p", "X3"))
        a1, a3 = med(ph_env, "A1", n), med(ph_env, "A3", n)
        if not any((x1, x4, x2, x3, a1, a3)):
            continue
        out(f"| {n} | {ms(x1)} | {ms(x4)} | {ms(x2)} | {ms(x3)} | {r(x1, x3, 2)}x | {ms(a1)} | {ms(a3)} | {r(a1, a3, 2)}x |")
    mx = {a: cvs(ph_wrap, a) for a in ("X1", "X4", "X2p", "X3")}
    mx.update({a: cvs(ph_env, a) for a in ("A1", "A3")})
    out("\nMax CV over the 9 sizes (5 reps each): " + ", ".join(f"{a} {pct(c, 2)}" for a, c in mx.items() if c is not None) + "\n")


def decomposition(ph_wrap, title, t1_arm="X1"):
    out(f"#### {title}\n")
    out("| n | total T1/T3 | adapter only T1/T4 | single-instance opt kernels T4/T2p | cross-instance SIMD T2p/T3 | "
        "adapter share (time / log) | single-inst. share (time / log) | cross-inst. share (time / log) | "
        "recovered without cross-instance SIMD (T1-T2p)/(T1-T3) |")
    out("|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    rows = []
    for n in SIZES:
        t1, t4, t2, t3 = med(ph_wrap, t1_arm, n), med(ph_wrap, "X4", n), med(ph_wrap, "X2p", n), med(ph_wrap, "X3", n)
        if not all((t1, t4, t2, t3)):
            continue
        tot, saved = math.log(t1 / t3), t1 - t3
        def sh(x, y):
            return f"{100*(x-y)/saved:.0f}% / {100*math.log(x/y)/tot:.0f}%"
        out(f"| {n} | {t1/t3:.2f}x | {t1/t4:.3f} | {t4/t2:.3f} | {t2/t3:.3f} | {sh(t1, t4)} | {sh(t4, t2)} | {sh(t2, t3)} | "
            f"{100*(t1-t2)/saved:.0f}% |")
        rows.append((n, t1, t4, t2, t3))
    out("")
    return rows


def width_one_regimes():
    out("#### Width-one regimes formed by the Go range plan (production ELF A*, X ELF X4e/X4z; mixed ELF ratios are labelled)\n")
    out("| n | X1 blst | W1 plan: A2e opt | W1 plan: X4e adapter+BLST | X1/X4e adapter | X4e/A2e opt width-one kernels [A vs X] | "
        "Z32 plan: A2z opt | Z32 plan: X4z adapter+BLST | X1/X4z adapter | X4z/A2z opt kernels [A vs X] | A2e/A3 cost of W1 plan | A2z/A3 cost of Z32 plan |")
    out("|---:|" + "---:|" * 11)
    for n in SIZES:
        x1 = med("wraparms", "X1", n)
        a2e, x4e, a2z, x4z, a3 = (med("envarms", "A2e", n), med("wraparms", "X4e", n), med("envarms", "A2z", n),
                                  med("wraparms", "X4z", n), med("envarms", "A3", n))
        out(f"| {n} | {ms(x1)} | {ms(a2e)} | {ms(x4e)} | {r(x1, x4e)} | {r(x4e, a2e)} | {ms(a2z)} | {ms(x4z)} | {r(x1, x4z)} | "
            f"{r(x4z, a2z)} | {r(a2e, a3)} | {r(a2z, a3)} |")
    out("")


def avx_table():
    out("#### avx (paper `avx` backend) on the same production ELF\n")
    out("| n | A1 blst | A3avx avx (default plan) | A2e48 avx W1 plan | A2z48 avx Z32 plan | A1/A3avx | A2e48/A3avx | A3avx/A3 (avx vs opt) |")
    out("|---:|" + "---:|" * 7)
    for n in SIZES:
        a1, a, e, z, a3 = (med("envarms", k, n) for k in ("A1", "A3avx", "A2e48", "A2z48", "A3"))
        out(f"| {n} | {ms(a1)} | {ms(a)} | {ms(e)} | {ms(z)} | {r(a1, a)} | {r(e, a)} | {r(a, a3)} |")
    out("")


def w3_table():
    if not any(med("wraparms", "X4w3", n) for n in SIZES):
        out("(w3 sensitivity arms not available)\n")
        return
    out("#### Thread-budget sensitivity: adapter arms with 3 ranges (= Prysm/blst's 3 workers at GOMAXPROCS=4), X ELF\n")
    out("| n | X1 blst (3 workers) | X4w3 adapter+BLST | X2pw3 adapter+width-one | X3w3 adapter+full | X1/X4w3 adapter | "
        "X4w3/X2pw3 single-inst. | X2pw3/X3w3 cross-inst. | X1/X3w3 total | adapter share (time) | X4w3/X4 (3 vs 4 ranges, BLST) | X3w3/X3 |")
    out("|---:|" + "---:|" * 11)
    for n in SIZES:
        x1, x4, x2, x3 = (med("wraparms", a, n) for a in ("X1", "X4w3", "X2pw3", "X3w3"))
        if not all((x1, x4, x2, x3)):
            continue
        share = f"{100*(x1-x4)/(x1-x3):.0f}%" if x1 > x3 else "-"
        out(f"| {n} | {ms(x1)} | {ms(x4)} | {ms(x2)} | {ms(x3)} | {r(x1, x4)} | {r(x4, x2)} | {r(x2, x3)} | {r(x1, x3, 2)}x | {share} | "
            f"{r(x4, med('wraparms', 'X4', n))} | {r(x3, med('wraparms', 'X3', n))} |")
    out("")


def g1_tables():
    if not any(med("wraparms-g1", "X3", n) for n in SIZES):
        out("(GOMAXPROCS=1 arms not available)\n")
        return
    ablation_table("envarms-g1", "wraparms-g1", "GOMAXPROCS=1 (one range, one blst worker; no thread parallelism in any arm), median ms")
    decomposition("wraparms-g1", "Decomposition at GOMAXPROCS=1 (X ELF: T1=X1, T4=X4, T2p=X2p, T3=X3)")
    out("| n | A2e opt W1 plan (G=1) | A3s opt single range (G=1) | A3 default (G=1) | A3/A3s | A2e/A3 |")
    out("|---:|---:|---:|---:|---:|---:|")
    for n in SIZES:
        e, s, a = med("envarms-g1", "A2e", n), med("envarms-g1", "A3s", n), med("envarms-g1", "A3", n)
        out(f"| {n} | {ms(e)} | {ms(s)} | {ms(a)} | {r(a, s)} | {r(e, a)} |")
    out("")


def cap_table():
    sizes = (2, 3, 4, 6, 8)
    if not any(med("cap", "K", n) for n in sizes):
        out("(cap sweep not available)\n")
        return
    out("#### Worker-cap sweep (`PRYSM_AVX_BATCH_WORKERS`), opt, GOMAXPROCS=4, SmallBatches, median ms (CV)\n")
    arms = ["K", "K"]
    labels = []
    for k in T:
        ph, lb, kk, nn = k.split("|")
        if ph == "cap" and kk == "api" and lb not in labels:
            labels.append(lb)
    order = ["K:blst"] + [f"K:opt-w{w}" for w in ("1", "2", "3", "4", "auto")]
    labels = [l for l in order if l in labels]
    out("| setting | " + " | ".join(f"n={n}" for n in sizes) + " |")
    out("|---|" + "---:|" * len(sizes))
    best = {}
    for lb in labels:
        row = []
        for n in sizes:
            s = T.get(f"cap|{lb}|api|{n}")
            row.append("-" if not s else f"{s['median']/1e6:.3f} ({100*s['cv']:.1f}%)")
            if s and lb != "K:blst":
                if n not in best or s["median"] < best[n][1]:
                    best[n] = (lb, s["median"])
        out(f"| {lb} | " + " | ".join(row) + " |")
    out("\nFastest opt setting per n: " + ", ".join(f"n={n}: {best[n][0].split('-')[-1]}" for n in sizes if n in best) + "\n")


def final_xcheck():
    out("#### Identical-input cross-check: `BenchmarkBackendFinal` (deterministic keys, in-process, workers=4, 1 s per leaf; median of 2 rounds per mode)\n")
    out("| n | blst leaf (all 6 runs) | opt leaf, mode blst (T4) | opt leaf, mode width1 (T2p) | opt leaf, mode native (T3) | T1/T3 | adapter share (time) | "
        "single-inst. share (time) | cross-inst. share (time) |")
    out("|---:|" + "---:|" * 8)
    for n in (1, 3, 4, 6, 8, 16, 32, 128, 1024):
        bl = []
        mode = {}
        for k, s in T.items():
            ph, lb, kk, nn = k.split("|")
            if ph != "wrapfinal" or nn != str(n) or not s:
                continue
            m = re.match(r"XF:(\w+)-round\d", lb)
            if kk == "final:w4:blst":
                bl.append(s["median"])
            elif kk == "final:w4:opt" and m:
                mode.setdefault(m[1], []).append(s["median"])
        if not bl or not all(k in mode for k in ("native", "width1", "blst")):
            continue
        t1 = statistics.median(bl)
        t4, t2, t3 = (statistics.median(mode[k]) for k in ("blst", "width1", "native"))
        sv = t1 - t3
        out(f"| {n} | {ms(t1)} | {ms(t4)} | {ms(t2)} | {ms(t3)} | {t1/t3:.2f}x | {100*(t1-t4)/sv:.0f}% | {100*(t4-t2)/sv:.0f}% | {100*(t2-t3)/sv:.0f}% |")
    out("")


def noturbo_table():
    out("#### Turbo OFF (sensitivity; production ELF, A arms only)\n")
    out("| n | A1 blst | A3 opt | A2e opt W1 plan | A2z opt Z32 plan | A1/A3 off | A1/A3 on | A2e/A3 off | A2e/A3 on | A1(off)/A1(on) | A3(off)/A3(on) |")
    out("|---:|" + "---:|" * 10)
    for n in SIZES:
        a1, a3, e, z = (med("envarms-noturbo", k, n) for k in ("A1", "A3", "A2e", "A2z"))
        b1, b3, be = med("envarms", "A1", n), med("envarms", "A3", n), med("envarms", "A2e", n)
        out(f"| {n} | {ms(a1)} | {ms(a3)} | {ms(e)} | {ms(z)} | {r(a1, a3, 2)} | {r(b1, b3, 2)} | {r(e, a3)} | {r(be, b3)} | {r(a1, b1, 2)} | {r(a3, b3, 2)} |")
    out("")


def checks_table():
    out("#### Acceptance cross-checks (ratios of medians)\n")
    out("| n | X1/A1 (blst, wrap vs prod ELF) | X3/A3 (opt, wrap vs prod ELF) | A3d/A3 (drift, 16 min apart) | final opt leaf / A3 | final blst leaf / A1 |")
    out("|---:|---:|---:|---:|---:|---:|")
    for n in SIZES:
        nf = 1024 if n == 1000 else n
        fa = [s["median"] for k, s in T.items() if s and k.split("|")[0] == "final" and k.split("|")[2] == "final:w4:opt" and k.split("|")[3] == str(nf)]
        fb = [s["median"] for k, s in T.items() if s and k.split("|")[0] == "final" and k.split("|")[2] == "final:w4:blst" and k.split("|")[3] == str(nf)]
        fa = statistics.median(fa) if fa else None
        fb = statistics.median(fb) if fb else None
        note = " (n=1024)" if n == 1000 else ""
        out(f"| {n} | {r(med('wraparms', 'X1', n), med('envarms', 'A1', n))} | {r(med('wraparms', 'X3', n), med('envarms', 'A3', n))} | "
            f"{r(med('envarms', 'A3d', n), med('envarms', 'A3', n))} | {r(fa, med('envarms', 'A3', n))}{note} | {r(fb, med('envarms', 'A1', n))}{note} |")
    out("")


# ------------------------------------------------------------------ B: breakdown
def stage_json(label):
    p = ROOT / "raw/stages" / (label.replace(":", "_") + ".json")
    return json.load(open(p)) if p.exists() else None


def buckets(label):
    p = ROOT / "prof" / f"cpu-{label}.buckets.json"
    if not p.exists():
        return None
    b = json.load(open(p))
    return {k: v / b["ops"] * 1e6 for k, v in b["buckets"].items()}, b


def stage_nsop(label, n):
    s = T.get(f"stages|{label}|api|{n}")
    return s["median"] if s else None


def breakdown_opt(n, mode="native", plan="default"):
    label = f"S:opt-{mode}-{plan}-n{n}"
    sj = stage_json(label)
    W = stage_nsop(label, n)
    if not sj or not W:
        return None
    W /= 1e3  # us
    rows = {x["stage"]: x for x in sj["rows"]}
    cpu = lambda s: rows[s]["us"] if s in rows else 0.0
    ph = sj["phases"]
    window = sum(ph.values())
    outside = W - window
    acc_stages = [("decompression (G2 signatures)", "decompression (G2 signatures)"),
                  ("subgroup check (G2 signatures)", "subgroup check (G2 signatures; G1 keys: 0 by design)"),
                  ("hash-to-curve (G2)", "hash-to-curve (G2)"),
                  ("hash point normalization (batch to affine)", "hash-to-curve: batch normalization"),
                  ("scalar mult G2 signatures (+ lane sum)", "scalar multiplication G2 (+ lane sum)"),
                  ("scalar mult G1 keys", "scalar multiplication G1"),
                  ("G1 normalization (batch to affine)", "scalar multiplication G1: batch normalization"),
                  ("Miller loops (range terms)", "Miller loops (range terms)"),
                  ("GT accumulation into context", "GT accumulation"),
                  ("range glue (padding, copies, Jacobian adds, loop)", "range glue (padding, copies, adds)")]
    range_cpu = sum(cpu(s) for s, _ in acc_stages)
    lines = []
    bk = buckets(f"opt-n{n}") if (mode, plan) == ("native", "default") else None
    if bk:
        b = bk[0]
        scal = b.get("Go random scalar generation", 0.0)
        buf = b.get("Go adapter buffer construction (copy sigs/pks, pools)", 0.0)
        lines.append(("Go: buffer construction (copy sigs, pks) [pprof]", "serial", min(buf, outside), None))
        lines.append(("Go: random scalar generation [pprof]", "serial", min(scal, max(outside - min(buf, outside), 0)), None))
        rest = outside - min(buf, outside) - min(scal, max(outside - min(buf, outside), 0))
        lines.append(("Go: entry/exit, pools, allocation, last free (remainder)", "serial", rest, None))
    else:
        lines.append(("Go: buffers + random scalars + entry/exit (outside native window)", "serial", outside, None))
    lines.append(("context init + plan + goroutine launch (ph0)", "serial", ph["ph0_init_to_acc"], None))
    for s, name in acc_stages:
        c = cpu(s)
        if c <= 0 and s != "range glue (padding, copies, Jacobian adds, loop)":
            continue
        lines.append((name, "parallel", ph["ph1_acc_span"] * c / range_cpu if range_cpu else 0.0, c))
    lines.append(("commits + merge tree + frees + channel sync (ph2)", "serial", ph["ph2_acc_to_fin"], cpu("context merge (blst_pairing_merge)")))
    fin = [("final verify: signature-term Miller", "final verify: signature-term Miller loop"),
           ("final verify: GT combine + final exponentiation", "final verify: GT combine + final exponentiation"),
           ("final-verify glue", "final verify: glue (to-affine, conj.)")]
    fsum = sum(cpu(s) for s, _ in fin) + cpu("final verify: aggregate signature to affine")
    for s, name in fin:
        c = cpu(s) + (cpu("final verify: aggregate signature to affine") if s == "final-verify glue" else 0)
        lines.append((name, "serial", ph["ph3_fin"] * c / fsum if fsum else 0.0, c))
    return dict(label=label, W=W, window=window, outside=outside, lines=lines, range_cpu=range_cpu,
                ncalls=sj["verifies"], phases=ph, total_cpu=sum(x["us"] for x in sj["rows"] if x["ctx"] != "derived") +
                cpu("range glue (padding, copies, Jacobian adds, loop)") + cpu("final-verify glue"))


def print_breakdown_opt(n):
    b = breakdown_opt(n)
    if not b:
        return
    W = b["W"]
    out(f"**opt (opt, adapter + full), n={n}: wall {W/1e3:.3f} ms per call** (instrumented ELF; {b['ncalls']} timed calls; "
        f"native window {b['window']/1e3:.3f} ms, outside {b['outside']:.1f} us)\n")
    out("| stage | phase | latency ms | share of latency | CPU ms (all threads) |")
    out("|---|---|---:|---:|---:|")
    for name, kind, us, c in b["lines"]:
        out(f"| {name} | {kind} | {us/1e3:.4f} | {100*us/W:.1f}% | {'-' if c is None else f'{c/1e3:.4f}'} |")
    out(f"| **total** | | **{sum(x[2] for x in b['lines'])/1e3:.3f}** | 100% | |")
    out("")


def breakdown_blst(n):
    label = f"S:blst-native-default-n{n}"
    sj = stage_json(label)
    W = stage_nsop(label, n)
    if not sj or not W:
        return None
    W /= 1e3
    rows = {x["stage"]: x for x in sj["rows"]}
    cpu = lambda s: rows[s]["us"] if s in rows else 0.0
    fv = cpu("blst backend: final verify")
    par = [("blst backend: decompression", "decompression (Go BatchUncompress -> blst_p2_uncompress)"),
           ("blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller)",
            "per-item aggregate: G2 subgroup + hash-to-curve + 2 scalar mults + buffered Miller loops"),
           ("blst backend: commit (Miller of buffered pairs)", "commit (Miller loops of still-buffered pairs)"),
           ("context merge (blst_pairing_merge)", "context merge"),
           ("context init (blst_pairing_init; malloc not included)", "context init")]
    bk = buckets(f"blst-n{n}")
    go = {}
    if bk:
        b = bk[0]
        go["Go: random scalar generation (mutex-protected, per item) [pprof]"] = b.get("Go random scalar generation", 0.0)
        go["Go: scheduler (create/park/wake, Gosched, channels) [pprof]"] = b.get(
            "Go scheduler: goroutine create/park/wake, channels, syscall entry", 0.0)
        go["Go: allocation + GC + binding glue [pprof]"] = b.get("Go allocation + GC", 0.0) + b.get("Go blst-binding glue", 0.0)
    pc = sum(cpu(s) for s, _ in par) + sum(go.values())
    rest = W - fv
    lines = []
    for s, name in par:
        c = cpu(s)
        lines.append((name, "parallel*", rest * c / pc if pc else 0.0, c))
    for name, c in go.items():
        lines.append((name, "parallel*", rest * c / pc if pc else 0.0, c))
    lines.append(("final verify: signature-term Miller + final exponentiation (BLST)", "serial", fv, fv))
    return dict(label=label, W=W, lines=lines, ncalls=sj["verifies"], native_cpu=sum(cpu(s) for s, _ in par) + fv)


def print_breakdown_blst(n):
    b = breakdown_blst(n)
    if not b:
        return
    W = b["W"]
    out(f"**Prysm/blst backend, n={n}: wall {W/1e3:.3f} ms per call** (instrumented ELF; {b['ncalls']} timed calls)\n")
    out("| stage | phase | latency ms (estimate) | share of latency | CPU ms (all threads) |")
    out("|---|---|---:|---:|---:|")
    for name, kind, us, c in b["lines"]:
        out(f"| {name} | {kind} | {us/1e3:.4f} | {100*us/W:.1f}% | {c/1e3:.4f} |")
    out(f"| **total** | | **{sum(x[2] for x in b['lines'])/1e3:.3f}** | 100% | |")
    out("")


def compact_breakdown():
    """One row per stage group, one column per n: latency ms (share)."""
    ns = [n for n in (1, 3, 4, 6, 8, 16, 32, 128, 1000) if breakdown_opt(n)]
    groups = [
        ("Go buffers + random scalars + entry/exit", lambda nm: nm.startswith("Go")),
        ("ctx init + plan + goroutine launch", lambda nm: nm.startswith("context init + plan")),
        ("decompression", lambda nm: nm.startswith("decompression")),
        ("G2 subgroup check", lambda nm: nm.startswith("subgroup")),
        ("hash-to-curve (+ normalization)", lambda nm: nm.startswith("hash-to-curve")),
        ("scalar multiplication G2 + G1 (+ normalization)", lambda nm: nm.startswith("scalar multiplication")),
        ("Miller loops (range terms) + GT accumulation", lambda nm: nm.startswith("Miller") or nm.startswith("GT acc")),
        ("range glue", lambda nm: nm.startswith("range glue")),
        ("commits + merge tree + frees + sync", lambda nm: nm.startswith("commits")),
        ("final verify: signature Miller loop", lambda nm: nm.startswith("final verify: signature")),
        ("final verify: final exponentiation (+ GT combine)", lambda nm: nm.startswith("final verify: GT")),
        ("final verify: glue", lambda nm: nm.startswith("final verify: glue")),
    ]
    out("| stage (opt, opt) | " + " | ".join(f"n={n}" for n in ns) + " |")
    out("|---|" + "---:|" * len(ns))
    bs = {n: breakdown_opt(n) for n in ns}
    for g, f in groups:
        row = []
        for n in ns:
            b = bs[n]
            us = sum(x[2] for x in b["lines"] if f(x[0]))
            row.append(f"{us/1e3:.3f} ({100*us/b['W']:.1f}%)")
        out(f"| {g} | " + " | ".join(row) + " |")
    out("| **total wall (instrumented)** | " + " | ".join(f"**{bs[n]['W']/1e3:.3f}**" for n in ns) + " |")
    out("| X3 median (5 x 3 s, uninstrumented) | " + " | ".join(ms(med('wraparms', 'X3', n)) for n in ns) + " |")
    out("")


def compact_breakdown_blst():
    ns = [n for n in (1, 3, 4, 6, 8, 16, 32, 128, 1000) if breakdown_blst(n)]
    if not ns:
        return
    groups = [
        ("decompression", lambda nm: nm.startswith("decompression")),
        ("per-item aggregate (subgroup + hash + scalar mults + buffered Miller)", lambda nm: nm.startswith("per-item")),
        ("commit (Miller of buffered pairs)", lambda nm: nm.startswith("commit")),
        ("context init + merge", lambda nm: nm.startswith("context")),
        ("Go: random scalars", lambda nm: "random scalar" in nm),
        ("Go: scheduler / allocation / glue", lambda nm: nm.startswith("Go: scheduler") or nm.startswith("Go: allocation")),
        ("final verify (signature Miller + final exp.)", lambda nm: nm.startswith("final verify")),
    ]
    out("| stage (Prysm/blst) | " + " | ".join(f"n={n}" for n in ns) + " |")
    out("|---|" + "---:|" * len(ns))
    bs = {n: breakdown_blst(n) for n in ns}
    for g, f in groups:
        row = []
        for n in ns:
            b = bs[n]
            sel = [x for x in b["lines"] if f(x[0])]
            if not sel:
                row.append("n/a (no pprof at this n)")
                continue
            us = sum(x[2] for x in sel)
            row.append(f"{us/1e3:.3f} ({100*us/b['W']:.1f}%)")
        out(f"| {g} | " + " | ".join(row) + " |")
    out("| **total wall (instrumented)** | " + " | ".join(f"**{bs[n]['W']/1e3:.3f}**" for n in ns) + " |")
    out("| X1 median (5 x 3 s, uninstrumented) | " + " | ".join(ms(med('wraparms', 'X1', n)) for n in ns) + " |")
    out("")


def lanes_table():
    out("#### Which stages gain from cross-instance lanes: native CPU per VMS call, width1 vs native (same ranges, X ELF stage timers)\n")
    names = ["decompression (G2 signatures)", "subgroup check (G2 signatures)", "hash-to-curve (G2)",
             "hash point normalization (batch to affine)", "scalar mult G2 signatures (+ lane sum)", "scalar mult G1 keys",
             "G1 normalization (batch to affine)", "Miller loops (range terms)", "GT accumulation into context",
             "range glue (padding, copies, Jacobian adds, loop)", "range kernel total (avxpos4_vms8_accumulate)"]
    ns = [n for n in (8, 16, 32, 128, 1000) if stage_json(f"S:opt-width1-default-n{n}") and stage_json(f"S:opt-native-default-n{n}")]
    out("| stage | " + " | ".join(f"n={n}: native / width1 CPU ms (ratio)" for n in ns) + " |")
    out("|---|" + "---:|" * len(ns))
    for nm in names:
        row = []
        for n in ns:
            a = {x["stage"]: x["us"] for x in stage_json(f"S:opt-native-default-n{n}")["rows"]}
            b = {x["stage"]: x["us"] for x in stage_json(f"S:opt-width1-default-n{n}")["rows"]}
            if nm == "range kernel total (avxpos4_vms8_accumulate)":
                acc = [x for x in names[:-1]]
                a[nm] = sum(a.get(x, 0) for x in acc)
                b[nm] = sum(b.get(x, 0) for x in acc)
            row.append(f"{a.get(nm, 0)/1e3:.3f} / {b.get(nm, 0)/1e3:.3f} ({b.get(nm, 0)/a[nm]:.2f}x)" if a.get(nm) else
                       f"{a.get(nm, 0)/1e3:.3f} / {b.get(nm, 0)/1e3:.3f}")
        out(f"| {nm} | " + " | ".join(row) + " |")
    out("")


def overhead_table():
    out("#### Stage-timer overhead (instrumented ns/op vs uninstrumented X ELF median at the same n and mode)\n")
    out("| run | instrumented ms | reference | reference ms | ratio |")
    out("|---|---:|---|---:|---:|")
    refs = {("opt", "native", "default"): "X3", ("opt", "width1", "default"): "X2p", ("opt", "blst", "default"): "X4",
            ("blst", "native", "default"): "X1", ("opt", "native", "Z32"): "A2z"}
    for k, s in sorted(T.items()):
        ph, lb, kk, nn = k.split("|")
        if ph != "stages" or kk != "api" or not s:
            continue
        m = re.match(r"S:(\w+)-(\w+)-(\w+)-n(\d+)", lb)
        if not m:
            continue
        ref = refs.get((m[1], m[2], m[3]))
        rph = "envarms" if ref == "A2z" else "wraparms"
        rv = med(rph, ref, int(m[4])) if ref else None
        out(f"| {lb} | {ms(s['median'])} | {ref or '-'} | {ms(rv)} | {r(s['median'], rv)} |")
    out("")


def miller_sharing():
    pb = json.load(open(ROOT / "results/tables.json"))["pb"]
    g = lambda row, n, impl, ph="pbc": statistics.median(pb[f"{ph}|{row}|{n}|{impl}"]) / 1190.4 if f"{ph}|{row}|{n}|{impl}" in pb else None
    n1, n2, n3 = g("narrow", 1, "opt"), g("narrow", 2, "opt"), g("narrow", 3, "opt")
    if not all((n1, n2, n3)):
        return
    b = (n3 - n1) / 2.0          # marginal cost of one more pair in the shared-accumulator narrow loop
    a = n1 - b
    out("#### Miller loop: shared-accumulator (algorithmic) saving vs lanes, isolated `pb_opt`, one pinned core, turbo ON (median of 3 runs, us)\n")
    out(f"narrow(k) = single-instance loop over k pairs sharing one accumulator: k=1 {n1:.1f}, k=2 {n2:.1f}, k=3 {n3:.1f} us; "
        f"linear fit narrow(k) ~ {a:.1f} + {b:.1f} k (extrapolated beyond k=3).\n")
    out("| n pairs | k x narrow(1) (width one, no sharing; = arm 2p) | narrow(n) extrapolated (sharing, no lanes) | sched(n) production opt (lanes + sharing) | BLST miller_loop_n(n) | "
        "total (k x narrow1)/sched | of which sharing (k x narrow1)/narrow(n) | of which lanes narrow(n)/sched | BLST/sched |")
    out("|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    for n in (2, 3, 4, 6, 8, 16, 32, 64):
        sc, bl = g("sched", n, "opt"), g("sched", n, "blst")
        if not sc:
            continue
        nn = a + b * n
        out(f"| {n} | {n*n1:.1f} | {nn:.1f}{'' if n <= 3 else ' (fit)'} | {sc:.1f} | {bl:.1f} | {n*n1/sc:.2f} | {n*n1/nn:.2f} | {nn/sc:.2f} | {bl/sc:.2f} |")
    fe_r, fe_b = g("fexp", 1, "opt"), g("fexp", 1, "blst")
    m_r, m_b = g("miller1", 1, "opt"), g("miller1", 1, "blst")
    out(f"\nSingle-instance kernels: Miller loop (one pair) opt {m_r:.1f} us vs BLST {m_b:.1f} us ({m_b/m_r:.2f}x); "
        f"final exponentiation opt {fe_r:.1f} us vs BLST {fe_b:.1f} us ({fe_b/fe_r:.2f}x).\n")


def lanes_only_estimate():
    """Modelled correction of arm 2p: give the width-one arm back the cross-item algorithmic batching that the
    production route also has (shared Miller accumulator, batch normalisation, one GT product per chunk, per-call glue),
    so that what remains between it and arm 3 is an estimate of the pure lane (cross-instance SIMD) effect."""
    pb = json.load(open(ROOT / "results/tables.json"))["pb"]
    g = lambda row, n: statistics.median(pb[f"pbc|{row}|{n}|opt"]) / 1190.4
    n1, n3 = g("narrow", 1), g("narrow", 3)
    b = (n3 - n1) / 2.0; a = n1 - b
    share = lambda k: k * n1 / (a + b * k) if k > 1 else 1.0
    plan_items = {8: 2, 16: 4, 32: 8, 128: 32, 1000: 64}   # items per Miller chunk in the default plan (64-item chunks)
    out("#### Modelled correction of the cross-instance share for algorithmic batching (estimate; see method)\n")
    out("| n | X2p measured ms | algorithmic batching restored (wall ms): Miller sharing / normalisation / GT products / per-call glue | X2p' = X2p minus that | "
        "upper-bound cross-inst. share (T2p-T3)/(T1-T3) | lanes-only estimate (T2p'-T3)/(T1-T3) | single-inst. + batching (T4-T2p')/(T1-T3) | adapter (T1-T4)/(T1-T3) |")
    out("|---:|---:|---|---:|---:|---:|---:|---:|")
    for n in (8, 16, 32, 128, 1000):
        sw, sn = stage_json(f"S:opt-width1-default-n{n}"), stage_json(f"S:opt-native-default-n{n}")
        t1, t4, t2, t3 = med("wraparms", "X1", n), med("wraparms", "X4", n), med("wraparms", "X2p", n), med("wraparms", "X3", n)
        if not (sw and sn and all((t1, t4, t2, t3))):
            continue
        w = {x["stage"]: x["us"] for x in sw["rows"]}; nt = {x["stage"]: x["us"] for x in sn["rows"]}
        acc = ["decompression (G2 signatures)", "subgroup check (G2 signatures)", "hash-to-curve (G2)",
               "hash point normalization (batch to affine)", "scalar mult G2 signatures (+ lane sum)", "scalar mult G1 keys",
               "G1 normalization (batch to affine)", "Miller loops (range terms)", "GT accumulation into context",
               "range glue (padding, copies, Jacobian adds, loop)"]
        rcpu = sum(w.get(x, 0) for x in acc)
        ph1 = sw["phases"]["ph1_acc_span"]
        k = plan_items[n]
        mil = w["Miller loops (range terms)"] * (1 - 1 / share(k))
        nor = (w["hash point normalization (batch to affine)"] + w["G1 normalization (batch to affine)"]) - \
              (nt["hash point normalization (batch to affine)"] + nt["G1 normalization (batch to affine)"])
        gtp = w["GT accumulation into context"] - nt["GT accumulation into context"]
        glu = w["range glue (padding, copies, Jacobian adds, loop)"] - nt["range glue (padding, copies, Jacobian adds, loop)"]
        f = ph1 / rcpu / 1e3   # CPU us -> wall ms in the parallel range phase
        parts = [mil * f, nor * f, gtp * f, glu * f]
        t2a = t2 / 1e6 - sum(parts)
        T1, T4, T3 = t1 / 1e6, t4 / 1e6, t3 / 1e6
        sv = T1 - T3
        out(f"| {n} | {t2/1e6:.3f} | {parts[0]:.3f} (k={k}, x{share(k):.2f}) / {parts[1]:.3f} / {parts[2]:.3f} / {parts[3]:.3f} | {t2a:.3f} | "
            f"{100*(t2/1e6-T3)/sv:.0f}% | {100*(t2a-T3)/sv:.0f}% | {100*(T4-t2a)/sv:.0f}% | {100*(T1-T4)/sv:.0f}% |")
    out("")


def conditions_summary():
    out("#### Run conditions (all timed invocations in raw/runs.jsonl)\n")
    runs = [json.loads(l) for l in open(ROOT / "raw/runs.jsonl") if l.strip()]
    by = {}
    for x in runs:
        if x.get("kind") not in ("go", "pb"):
            continue
        ph = x["phase"]
        d = by.setdefault(ph, dict(n=0, rc=set(), nt=set(), loads=[], waited=[], timeouts=0, foreign=0, mhz=[], start=x.get("start"), end=x.get("end")))
        d["n"] += 1; d["rc"].add(x.get("rc")); d["nt"].add(x.get("no_turbo")); d["end"] = x.get("end")
        c = x.get("cond")
        if c and os.path.exists(c):
            t = open(c).read()
            m = re.search(r"idle ok load=([\d.]+) waited=(\d+)s", t)
            if m:
                d["loads"].append(float(m[1])); d["waited"].append(int(m[2]))
            if "IDLE TIMEOUT" in t:
                d["timeouts"] += 1
            if re.search(r"foreign=\[[^\]]", t):
                d["foreign"] += 1
        mz = c[:-5] + ".mhz" if c else None
        if mz and os.path.exists(mz):
            for line in open(mz):
                mm = re.search(r"MHz=(.*)$", line)
                if mm:
                    d["mhz"] += [float(v) for v in mm[1].split()]
    out("| phase | invocations | rc | no_turbo | load at start (max) | idle wait s (max) | idle timeouts | runs with a foreign heavy process in a .cond snapshot | MHz samples during runs (min-median-max) | first start - last end |")
    out("|---|---:|---|---|---:|---:|---:|---:|---|---|")
    for ph, d in by.items():
        mz = d["mhz"]
        mzs = f"{min(mz):.0f}-{statistics.median(mz):.0f}-{max(mz):.0f}" if mz else "-"
        out(f"| {ph} | {d['n']} | {sorted(d['rc'])} | {sorted(d['nt'])} | {max(d['loads']) if d['loads'] else '-'} | "
            f"{max(d['waited']) if d['waited'] else '-'} | {d['timeouts']} | {d['foreign']} | {mzs} | {d['start'][:16]} - {(d['end'] or '')[:16]} |")
    out("")


def main():
    import sys
    what = sys.argv[1] if len(sys.argv) > 1 else "all"
    if what in ("all", "A"):
        ablation_table("envarms", "wraparms", "Ablation arms, GOMAXPROCS=4, turbo ON, median ms per VerifyMultipleSignatures call (5 x 3 s)")
        decomposition("wraparms", "Decomposition of the blst -> full speedup (one ELF: T1=X1, T4=X4, T2p=X2p, T3=X3)")
        checks_table()
        width_one_regimes()
        avx_table()
        w3_table()
        final_xcheck()
        noturbo_table()
        if any(med("wraparms-noturbo", "X3", n) for n in SIZES):
            ablation_table("envarms-noturbo", "wraparms-noturbo", "Turbo OFF (1.2 GHz), GOMAXPROCS=4, median ms")
            decomposition("wraparms-noturbo", "Decomposition at turbo OFF (X ELF)")
        g1_tables()
        miller_sharing()
        cap_table()
    if what in ("all", "B"):
        out("#### Breakdown summary, opt (opt adapter + full), latency ms (share of wall)\n")
        compact_breakdown()
        out("#### Breakdown summary, Prysm/blst, latency ms (share of wall; parallel part apportioned by CPU)\n")
        compact_breakdown_blst()
        lanes_table()
        lanes_only_estimate()
        overhead_table()
    if what in ("all", "B2"):
        for n in (1, 3, 4, 6, 8, 16, 32, 128, 1000):
            print_breakdown_opt(n)
        for n in (1, 3, 4, 6, 8, 16, 32, 128, 1000):
            print_breakdown_blst(n)
    if what in ("all", "C"):
        conditions_summary()


if __name__ == "__main__":
    main()
