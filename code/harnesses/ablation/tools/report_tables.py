#!/usr/bin/env python3
"""Build the REPORT.md ablation tables from results/tables.json (parse_bench.py output).

Arms (turbo ON, GOMAXPROCS=4, 5 x 3 s, medians):
  X ELF (link-time wrap, one binary): X1 blst backend, X4 adapter+BLST per item (no SIMD),
     X2p adapter+width-one opt kernels (same ranges), X3 adapter+full opt (native),
     X4e / X4z: X4 on the W1 / Z32 range plans.
  production ELF: A1 blst, A3 opt, A2e opt on W1 plan (n one-item ranges), A2z opt on Z32 plan,
     A3d drift repeat of A3, A3avx/A2e48/A2z48 = avx paper backend.
Decomposition uses X-ELF arms only (T1=X1, T4=X4, T2p=X2p, T3=X3):
  T1/T3 = (T1/T4) x (T4/T2p) x (T2p/T3); log share = ln(step)/ln(T1/T3);
  additive share = time saved by the step / (T1 - T3).
Never fabricates: a missing cell prints '-'.
"""
import json
import math
import sys
from pathlib import Path

ROOT = Path(__import__('os').path.expandvars("$WORK/ablation"))
SIZES = (1, 3, 4, 6, 8, 16, 32, 128, 1000)


def load(sfx=""):
    t = json.load(open(ROOT / "results/tables.json"))["cells"]
    out = {}
    for k, s in t.items():
        ph, lb, key, n = k.split("|")
        if key != "api" or s is None:
            continue
        if ph not in ("envarms" + sfx, "wraparms" + sfx):
            continue
        out[(lb.split(":")[0], int(n))] = s
    return out


def main():
    sfx = sys.argv[1] if len(sys.argv) > 1 else ""
    c = load(sfx)
    g = lambda a, n: c.get((a, n), {}).get("median")
    ms = lambda x: "-" if x is None else f"{x/1e6:.3f}"
    def cell(a, n):
        s = c.get((a, n))
        if not s:
            return "-"
        return f"{s['median']/1e6:.3f}" + (f" ({100*s['cv']:.1f}%)" if s['cv'] >= 0.02 else "")
    arms = [("X1", "blst (Prysm/blst)"), ("X4", "adapter + BLST per item (no SIMD)"),
            ("X2p", "adapter + width-one opt kernels"), ("X3", "adapter + full opt (8/4/2/1 lanes)"),
            ("A1", "blst, prod ELF"), ("A3", "opt, prod ELF"), ("A3d", "opt prod ELF, drift repeat"),
            ("A2e", "opt, W1 plan (n one-item ranges), prod ELF"), ("X4e", "adapter+BLST, W1 plan"),
            ("A2z", "opt, Z32 plan, prod ELF"), ("X4z", "adapter+BLST, Z32 plan"),
            ("A3avx", "avx avx, prod ELF"), ("A2e48", "avx avx, W1 plan"), ("A2z48", "avx avx, Z32 plan")]
    arms = [(a, d) for a, d in arms if any(g(a, n) for n in SIZES)]
    print(f"### Ablation arms (median ms per VerifyMultipleSignatures call; CV shown when >= 2%) {sfx}\n")
    print("| arm | description | " + " | ".join(f"n={n}" for n in SIZES) + " |")
    print("|---|---|" + "---:|" * len(SIZES))
    for a, d in arms:
        print(f"| {a} | {d} | " + " | ".join(cell(a, n) for n in SIZES) + " |")
    print()
    print("### Decomposition of the blst -> full speedup (X ELF only: T1=X1, T4=X4, T2p=X2p, T3=X3)\n")
    print("| n | T1/T3 total | T1/T4 adapter only | T4/T2p single-instance opt kernels | T2p/T3 cross-instance lanes (+ cross-item batching) |"
          " adapter share log / additive | single-inst share log / additive | cross-inst share log / additive |")
    print("|---:|---:|---:|---:|---:|---:|---:|---:|")
    for n in SIZES:
        t1, t4, t2, t3 = g("X1", n), g("X4", n), g("X2p", n), g("X3", n)
        if not all((t1, t4, t2, t3)):
            print(f"| {n} | - | - | - | - | - | - | - |")
            continue
        tot = math.log(t1 / t3); saved = t1 - t3
        def sh(x, y):
            return f"{100*math.log(x/y)/tot:.0f}% / {100*(x-y)/saved:.0f}%" if t1 > t3 else "-"
        print(f"| {n} | {t1/t3:.3f} | {t1/t4:.3f} | {t4/t2:.3f} | {t2/t3:.3f} | {sh(t1, t4)} | {sh(t4, t2)} | {sh(t2, t3)} |")
    print()
    print("### Cross-checks\n")
    print("| n | A1/X1 (blst, prod vs wrap ELF) | A3/X3 (opt, prod vs wrap ELF) | A3d/A3 (drift) | A1/A3 prod-ELF speedup | "
          "X4e/A2e (W1 plan: BLST vs opt, mixed ELF) | X1/X4e | X4z/A2z (Z32 plan, mixed ELF) | X1/X4z | A2e/A3 (cost of width one via ranges) |")
    print("|---:|" + "---:|" * 9)
    def r(x, y):
        return f"{x/y:.3f}" if x and y else "-"
    for n in SIZES:
        print(f"| {n} | {r(g('A1', n), g('X1', n))} | {r(g('A3', n), g('X3', n))} | {r(g('A3d', n), g('A3', n))} | "
              f"{r(g('A1', n), g('A3', n))} | {r(g('X4e', n), g('A2e', n))} | {r(g('X1', n), g('X4e', n))} | "
              f"{r(g('X4z', n), g('A2z', n))} | {r(g('X1', n), g('X4z', n))} | {r(g('A2e', n), g('A3', n))} |")
    print()


if __name__ == "__main__":
    main()
