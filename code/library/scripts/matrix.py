#!/usr/bin/env python3
"""Enumerate the planned design space without implying implementations exist."""
import argparse
from collections import Counter
import csv
from itertools import product
import json
from pathlib import Path
from evidence import fingerprint

ROOT = Path(__file__).resolve().parents[1]


def read_matrix():
    return json.loads((ROOT / "experiments/matrix.json").read_text())


def candidates(spec):
    for group in spec["groups"]:
        axes = (group.get("radices", spec["radices"]), group["layouts"], group["organizations"],
                group["inner_schedules"], spec["reducers"], group["placements"],
                group["implementation_kinds"], spec["input_multiples"])
        for radix, layout, outer, inner, reducer, placement, kind, bound in product(*axes):
            operation = group["operation"]
            key = f"r{radix}/{layout}/{operation}/{outer}/{inner}/{reducer}/{placement}/{kind}/lt{bound}p"
            yield dict(candidate=key, state="planned", group=group["name"],
                       radix=radix, layout=layout, operation=operation,
                       organization=outer, inner_schedule=inner, reducer=reducer,
                       reduction_placement=placement, implementation_kind=kind,
                       input_multiple=bound, output_multiple=spec["output_multiple"],
                       **spec["layouts"][layout])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--summary", action="store_true")
    parser.add_argument("--csv", type=Path)
    args = parser.parse_args()
    rows = list(candidates(read_matrix()))
    registry_path = ROOT / "experiments/implemented.json"
    implemented = json.loads(registry_path.read_text())["kernels"] if registry_path.exists() else []
    status_path = ROOT / "experiments/status.json"
    status = json.loads(status_path.read_text()) if status_path.exists() else {}
    current = status.get("source_fingerprint") == fingerprint()
    checked = current and bool(status.get("validations"))
    measured = current and bool(status.get("measurements"))
    index = {(r["radix"], r["layout"], r["operation"], r["organization"], r["inner"],
              r["reducer"], r["placement"], r["implementation_kind"]): r for r in implemented}
    for row in rows:
        key = tuple(row[k] for k in ("radix", "layout", "operation", "organization", "inner_schedule",
                                    "reducer", "reduction_placement", "implementation_kind"))
        if key in index and row["input_multiple"] <= index[key]["input_multiple"]:
            row["state"] = "measured" if measured else "correctness_checked" if checked else "implemented"
    if args.csv:
        args.csv.parent.mkdir(parents=True, exist_ok=True)
        with args.csv.open("w", newline="") as out:
            writer = csv.DictWriter(out, fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)
        print(f"Wrote {len(rows)} design contract cases with current status to {args.csv}")
    if args.summary or not args.csv:
        counts=Counter(r["implementation_kind"] for r in implemented)
        print(f"Design candidate/contract cases: {len(rows)}; implemented kernels: {len(implemented)} "
              f"(native={counts['native']}, adapter={counts['adapter']})")
        print("Contract-case states: " + ", ".join(f"{k}={v}" for k, v in sorted(Counter(r["state"] for r in rows).items())))
        print("Lazy tiers count as contract cases, not necessarily distinct binaries.")
        for (radix, field, operation), count in sorted(Counter(
                (r["radix"], r["field"], r["operation"]) for r in rows).items()):
            print(f"r{radix} {field:3s} {operation}: {count}")


if __name__ == "__main__":
    main()
