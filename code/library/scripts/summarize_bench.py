#!/usr/bin/env python3
"""Summarize raw samples without selecting a production kernel or radix."""
import argparse
from collections import defaultdict
import csv
from pathlib import Path
import statistics


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    with args.input.open() as f:
        raw = list(csv.DictReader(f))
    groups = defaultdict(list)
    for r in raw: groups[(r["kernel"], r["mode"])].append(r)
    rows = []
    for (_, mode), data in groups.items():
        row = {k: data[0][k] for k in ("kernel", "radix", "vector_bits", "instances", "layout", "operation", "organization", "inner", "placement")}
        row["implementation_kind"]=data[0].get("implementation_kind","native")
        row.update(mode=mode, samples=len(data))
        for label, col in (("tsc", "tsc_ticks"), ("cycles", "pmu_cycles")):
            v = [int(d[col])/int(d["calls"]) for d in data if d[col]]
            row[f"{label}_samples"] = len(v)
            if v:
                median = statistics.median(v)
                q = statistics.quantiles(v, n=10, method="inclusive") if len(v) >= 2 else [v[0]] * 9
                row[f"{label}_per_call"] = median
                row[f"{label}_per_instance"] = median/int(row["instances"])
                row[f"{label}_p10_call"], row[f"{label}_p90_call"] = q[0], q[-1]
            else:
                for suffix in ("per_call", "per_instance", "p10_call", "p90_call"):
                    row[f"{label}_{suffix}"] = ""
        rows.append(row)
    rows.sort(key=lambda r: (r["layout"], r["operation"], r["mode"], r["tsc_per_call"]))
    with args.output.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]))
        writer.writeheader(); writer.writerows(rows)
    unit = "cycles" if all(r["cycles_samples"] == r["samples"] for r in rows) else "tsc"
    print(f"Measured candidates only; ranking metric={unit}, median per useful instance")
    for mode in ("dependent", "independent4"):
        for layout, op in sorted({(r["layout"], r["operation"]) for r in rows}):
            group = [r for r in rows if (r["layout"], r["operation"], r["mode"]) == (layout, op, mode)]
            if not group:
                continue
            best = min(group, key=lambda r: r[f"{unit}_per_call"])
            print(f"{mode:12s} {layout:14s} {op} {best[f'{unit}_per_instance']:.2f} {unit}/instance {best['kernel']}")
    print(f"Full summary: {args.output}")


if __name__ == "__main__":
    main()
