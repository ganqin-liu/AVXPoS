#!/usr/bin/env python3
"""Static instruction counts; stack references are not claimed to be spill counts."""
import argparse
import csv
import json
from pathlib import Path
import re
import subprocess

from evidence import ROOT, sha256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--point8", action="store_true", help="inspect point, SOP and point-specific M kernels")
    parser.add_argument("--jacobian8", action="store_true", help="inspect the complete Jacobian candidates")
    parser.add_argument("--jacobian8-add", action="store_true", help="inspect the specialized unequal-point Jacobian ADD candidates")
    args = parser.parse_args()
    registry = {r["symbol"]: r for r in json.loads((ROOT / "experiments/implemented.json").read_text())["kernels"]}
    if args.point8:
        spec = json.loads((ROOT / "experiments/point8-implemented.json").read_text())
        registry = {}
        for r in spec["fields"]:
            registry[r["mul"]] = dict(implementation_kind="native", layout=f'fp{r["components"]}_8_mul')
        for r in spec["sops"]:
            registry[r["symbol"]] = dict(implementation_kind="native", layout=f'fp{r["components"]}_8_sop')
        for r in spec["points"]:
            registry[r["symbol"]] = dict(implementation_kind="native", layout=f'g{r["group"]}_8_{r["operation"]}')
    if args.jacobian8:
        spec = json.loads((ROOT / "experiments/jacobian8-implemented.json").read_text())
        registry = {r["symbol"]: dict(implementation_kind="native", layout=f'g{r["group"]}_jac8_{r["operation"]}') for r in spec["kernels"]}
    if args.jacobian8_add:
        spec = json.loads((ROOT / "experiments/jacobian8-add-implemented.json").read_text())
        registry = {r["symbol"]: dict(implementation_kind="native", layout=f'g{r["group"]}_jac8_{r["operation"]}') for r in spec["kernels"]}
    names = set(registry)
    asm = subprocess.check_output(["objdump", "-d", "-M", "intel", str(args.binary)], text=True)
    args.output.with_suffix(".asm").write_text(asm)
    functions, current = {}, None
    for line in asm.splitlines():
        label = re.match(r"^[0-9a-f]+ <([^>]+)>:", line)
        if label:
            current = label[1] if label[1] in names else None
            if current: functions[current] = []
        elif current and re.match(r"\s*[0-9a-f]+:", line):
            fields = line.split("\t")
            if len(fields) >= 3 and fields[-1].strip():
                functions[current].append(fields[-1].strip())
    symbols = subprocess.check_output(["nm", "-S", "--defined-only", str(args.binary)], text=True)
    sizes = {m[3]: int(m[1], 16) for line in symbols.splitlines() if len(m := line.split()) == 4}
    rows = []
    for name in sorted(names):
        inst = functions.get(name, [])
        if not inst: raise SystemExit(f"Missing disassembly for {name}")
        ops = [i.split()[0] for i in inst]
        rows.append(dict(kernel=name, implementation_kind=registry[name]["implementation_kind"],
                         layout=registry[name]["layout"], code_bytes=sizes.get(name, 0), instructions=len(inst),
                         ifma_lo=ops.count("vpmadd52luq"), ifma_hi=ops.count("vpmadd52huq"),
                         vector_adds=ops.count("vpaddq"),
                         vector_masks=sum(op.startswith(("vpand", "vand")) for op in ops),
                         shifts=sum(op.startswith(("vpsll", "vpsrl", "vpsra")) for op in ops),
                         shuffles=sum(op.startswith(("vperm", "vshuf", "vpunpck")) for op in ops),
                         stack_memory_instructions=sum(bool(re.search(r"\[(?:r[bs]p)(?:\+|\]|-)", i)) for i in inst),
                         conditional_branches=sum(op.startswith("j") and op != "jmp" for op in ops),
                         calls=ops.count("call"), jumps=ops.count("jmp")))
    with args.output.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0])); writer.writeheader(); writer.writerows(rows)
    for kind in ("native", "adapter"):
        selected=[r for r in rows if r["implementation_kind"]==kind]
        print(f"Inspected {len(selected)} {kind} kernels; conditional branches={sum(r['conditional_branches'] for r in selected)}, "
              f"calls={sum(r['calls'] for r in selected)}, jumps={sum(r['jumps'] for r in selected)}")
    print(f"binary_sha256={sha256(args.binary)}")


if __name__ == "__main__":
    main()
