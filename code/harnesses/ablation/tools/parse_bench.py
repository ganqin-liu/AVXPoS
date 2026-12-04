#!/usr/bin/env python3
"""Parse the ablation run manifest and Go benchmark / pb_opt logs into tables.

Input : ablation/raw/runs.jsonl (one record per invocation, written by
        run_ablation.sh) and the logs it points to.
Output: ablation/results/tables.md, ablation/results/tables.json
Never fabricates: a cell without samples is printed as '-'.
Usage : parse_bench.py [--root $WORK/ablation]
"""
import argparse
import json
import math
import re
import statistics
from collections import defaultdict
from pathlib import Path

TSC_MHZ = 1190.4  # kernel log: "tsc: Detected 1190.400 MHz TSC"
LINE = re.compile(r"^(Benchmark\S+?)(?:-\d+)?\s+(\d+)\s+([\d.]+) ns/op(.*)$")
PB = re.compile(r"^PB,([^,]+),(\d+),([^,]+),(\d+),(\d+),([\d.]+)$")
SIZES = (1, 3, 4, 6, 8, 16, 32, 128, 1000)


def key_of(name):
    m = re.match(r"BenchmarkVerifyMultipleSignatures_SmallBatches/n=(\d+)$", name)
    if m:
        return "api", int(m[1])
    if name == "BenchmarkVerifyMultipleSignatures_Attestations":
        return "api", 128
    m = re.match(r"BenchmarkRealVerifyPath_BackendCompare/backend=[^/]+/MAV/n=(\d+)$", name)
    if m:
        return "api", int(m[1])
    m = re.match(r"BenchmarkBackendFinal/workers=(\d+)/VMS/n=(\d+)/(\w+)$", name)
    if m:
        return f"final:w{m[1]}:{m[3]}", int(m[2])
    if name.endswith("AVXBridgeCgoNoop"):
        return "cgonoop", 0
    return name, None


def parse_log(path):
    rows, banner = [], set()
    for line in Path(path).read_text(errors="replace").splitlines():
        if line.startswith("ABLWRAP "):
            m = re.search(r"mode=(\w+)", line)
            if m:
                banner.add(m[1])
        m = LINE.match(line.strip())
        if not m:
            continue
        extra = m[4]
        bop = re.search(r"([\d.]+) B/op", extra)
        aop = re.search(r"([\d.]+) allocs/op", extra)
        k, n = key_of(m[1])
        rows.append(dict(name=m[1], key=k, n=n, iters=int(m[2]), ns=float(m[3]),
                         bop=float(bop[1]) if bop else None, allocs=float(aop[1]) if aop else None))
    return rows, sorted(banner)


def stats(v):
    if not v:
        return None
    med = statistics.median(v)
    cv = statistics.pstdev(v) / statistics.mean(v) if len(v) > 1 else 0.0
    return dict(median=med, min=min(v), max=max(v), reps=len(v), cv=cv)


def fmt_ms(s):
    return "-" if not s else f"{s['median']/1e6:.3f} ({s['reps']})"


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--root", type=Path, default=Path(__import__('os').path.expandvars("$WORK/ablation")))
    a = ap.parse_args()
    root = a.root
    man = root / "raw/runs.jsonl"
    runs = [json.loads(l) for l in man.read_text().splitlines() if l.strip()] if man.exists() else []
    out = root / "results"
    out.mkdir(exist_ok=True)
    cells = defaultdict(list)       # (phase, label, key, n) -> [ns]
    allocs = defaultdict(list)
    pb = defaultdict(list)          # (phase, row, n, impl) -> [tsc]
    notes = []
    for r in runs:
        log = Path(r["log"])
        if not log.exists():
            notes.append(f"missing log {log}")
            continue
        if r.get("kind") == "pb":
            for line in log.read_text().splitlines():
                m = PB.match(line.strip())
                if m:
                    pb[(r["phase"], m[1], int(m[2]), m[3])].append(float(m[6]))
            continue
        rows, banner = parse_log(log)
        want = r.get("env", {}).get("ABL_VMS_KERNEL")
        if r.get("binary_kind") in ("ablwrap", "stagewrap") and r.get("env", {}).get("PRYSM_BLS_BACKEND") == "opt":
            expect = want or "native"
            if banner and banner != [expect]:
                notes.append(f"{r['label']}: banner modes {banner} != {expect} in {log}")
            if not banner:
                notes.append(f"{r['label']}: no ABLWRAP banner (wrapper never called?) in {log}")
        if r.get("rc", 0) != 0:
            notes.append(f"{r['label']} ({r['phase']}): rc={r.get('rc')} log={log}")
        for row in rows:
            cells[(r["phase"], r["label"], row["key"], row["n"])].append(row["ns"])
            if row["allocs"] is not None:
                allocs[(r["phase"], r["label"], row["key"], row["n"])].append(row["allocs"])
    table = {"|".join(map(str, k)): stats(v) for k, v in cells.items()}
    md = ["# Ablation tables (medians of ns/op shown as ms; reps in parentheses)", ""]
    if notes:
        md += ["## Notes / anomalies", ""] + [f"- {x}" for x in notes] + [""]
    phases = sorted({k[0] for k in cells})
    for ph in phases:
        labels = sorted({k[1] for k in cells if k[0] == ph and k[2] == "api"})
        if labels:
            ns = sorted({k[3] for k in cells if k[0] == ph and k[2] == "api"})
            md += [f"## {ph}: public-API VMS (SmallBatches / Attestations / RealVerifyPath MAV)", "",
                   "| label | " + " | ".join(f"n={n}" for n in ns) + " |",
                   "|---|" + "---:|" * len(ns)]
            for lb in labels:
                md.append(f"| {lb} | " + " | ".join(fmt_ms(stats(cells.get((ph, lb, 'api', n), []))) for n in ns) + " |")
            md.append("")
        fkeys = sorted({(k[1], k[2]) for k in cells if k[0] == ph and k[2].startswith("final:")})
        if fkeys:
            ns = sorted({k[3] for k in cells if k[0] == ph and k[2].startswith("final:")})
            md += [f"## {ph}: BackendFinal (identical deterministic inputs, in-process)", "",
                   "| run label | leaf | " + " | ".join(f"n={n}" for n in ns) + " |",
                   "|---|---|" + "---:|" * len(ns)]
            for lb, k in fkeys:
                md.append(f"| {lb} | {k} | " + " | ".join(fmt_ms(stats(cells.get((ph, lb, k, n), []))) for n in ns) + " |")
            md.append("")
        cg = [(k, v) for k, v in cells.items() if k[0] == ph and k[2] == "cgonoop"]
        for k, v in cg:
            s = stats(v)
            md += [f"## {ph}: cgo no-op crossing", "", f"- {k[1]}: median {s['median']:.1f} ns/call over {s['reps']} reps", ""]
    # Ablation decomposition.  Arms are identified by label prefix (text before ':'):
    #   production ELF (phase envarms<sfx>): A1 blst, A3 opt, A2e opt W1 plan, A2z opt Z32 plan
    #   link-time ELF (phase wraparms<sfx>): X3 opt native, X2p width1, X4 blst kernel, X4e/X4z on W1/Z32 plans
    def arm(prefix, pset, n):
        for (ph, lb, k, nn), v in cells.items():
            if ph in pset and k == "api" and nn == n and lb.split(":")[0] == prefix:
                return stats(v)["median"]
        return None
    sfxs = sorted({ph[len(p):] for ph in phases for p in ("envarms", "wraparms") if ph.startswith(p)})
    for sfx in sfxs:
        pset = {"envarms" + sfx, "wraparms" + sfx}
        if not any(arm("X4", pset, n) for n in SIZES):
            continue
        md += [f"## Decomposition ({' + '.join(sorted(pset))}); ratio = slower/faster; [share] = ln(ratio)/ln(T1/T3)", "",
               "| n | T1 blst | T4 adapter+BLST | T2p width1 | T3 adaptive | T1/T4 adapter | T4/T2p single-inst SIMD | "
               "T2p/T3 cross-inst SIMD | T1/T3 total | T3 prod/T3 wrap | T2e W1 | T4e W1 | T1/T4e | T4e/T2e | T2z Z32 | T4z Z32 | T1/T4z | T4z/T2z |",
               "|---:|" + "---:|" * 18]
        for n in SIZES:
            v = {k: arm(k, pset, n) for k in ("A1", "A3", "A2e", "A2z", "X3", "X2p", "X4", "X4e", "X4z")}
            t1, t3 = v["A1"], v["X3"] or v["A3"]
            def ms(x):
                return f"{x/1e6:.3f}" if x else "-"
            def r(x, y, share=False):
                if not (x and y):
                    return "-"
                txt = f"{x/y:.3f}"
                if share and t1 and t3 and t1 > t3:
                    txt += f" [{100*math.log(x/y)/math.log(t1/t3):.0f}%]"
                return txt
            md.append("| " + " | ".join([str(n), ms(t1), ms(v["X4"]), ms(v["X2p"]), ms(t3),
                                         r(t1, v["X4"], True), r(v["X4"], v["X2p"], True), r(v["X2p"], t3, True),
                                         r(t1, t3), r(v["A3"], v["X3"]), ms(v["A2e"]), ms(v["X4e"]), r(t1, v["X4e"]),
                                         r(v["X4e"], v["A2e"]), ms(v["A2z"]), ms(v["X4z"]), r(t1, v["X4z"]),
                                         r(v["X4z"], v["A2z"])]) + " |")
        md.append("")
    if pb:
        md += ["## pb_opt (single pinned core, TSC ticks -> us at %.1f MHz)" % TSC_MHZ, "",
               "| phase | row | n | impl | median ticks | us | reps |", "|---|---|---:|---|---:|---:|---:|"]
        for (ph, row, n, impl), v in sorted(pb.items()):
            m = statistics.median(v)
            md.append(f"| {ph} | {row} | {n} | {impl} | {m:,.0f} | {m/TSC_MHZ:,.1f} | {len(v)} |")
        md.append("")
    (out / "tables.md").write_text("\n".join(md) + "\n")
    (out / "tables.json").write_text(json.dumps(dict(cells=table, pb={"|".join(map(str, k)): v for k, v in pb.items()},
                                                     allocs={"|".join(map(str, k)): v for k, v in allocs.items()},
                                                     notes=notes), indent=1) + "\n")
    print("\n".join(md))


if __name__ == "__main__":
    main()
