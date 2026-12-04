#!/usr/bin/env python3
"""Run one pinned benchmark, preserving raw output and a reproducibility record."""
import argparse
import csv
from datetime import datetime, timezone
import json
from pathlib import Path
import platform
import subprocess

from evidence import ROOT, fingerprint, sha256, source_files


def read_optional(path):
    path = Path(path)
    return path.read_text().strip() if path.exists() else None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path, help="file prefix, without suffix")
    parser.add_argument("--iterations", type=int, default=4096)
    parser.add_argument("--rounds", type=int, default=9)
    parser.add_argument("--cpu", type=int, default=1)
    parser.add_argument("--filter")
    args = parser.parse_args()
    binary = args.binary.resolve()
    prefix = args.output.resolve()
    prefix.parent.mkdir(parents=True, exist_ok=True)
    if any(prefix.with_suffix(suffix).exists() for suffix in (".csv", ".json", ".log")):
        parser.error("Output prefix already exists; use a new prefix to preserve raw evidence")
    command = [str(binary), str(args.iterations), str(args.rounds), str(args.cpu)]
    if args.filter: command.append(args.filter)
    meta = dict(timestamp=datetime.now(timezone.utc).isoformat(), command=command,
                binary_sha256=sha256(binary), source_fingerprint=fingerprint(), source_files=source_files(),
                platform=platform.platform(), cpuinfo=read_optional("/proc/cpuinfo"),
                no_turbo=read_optional("/sys/devices/system/cpu/intel_pstate/no_turbo"),
                governor=read_optional(f"/sys/devices/system/cpu/cpu{args.cpu}/cpufreq/scaling_governor"),
                siblings=read_optional(f"/sys/devices/system/cpu/cpu{args.cpu}/topology/thread_siblings_list"),
                perf_event_paranoid=read_optional("/proc/sys/kernel/perf_event_paranoid"),
                filter=args.filter, cpu=args.cpu, iterations=args.iterations, rounds=args.rounds)
    with prefix.with_suffix(".csv").open("w") as out, prefix.with_suffix(".log").open("w") as err:
        run = subprocess.run(command, stdout=out, stderr=err)
    meta["exit_code"] = run.returncode
    meta["raw_csv"] = str(prefix.with_suffix(".csv"))
    meta["raw_sha256"] = sha256(prefix.with_suffix(".csv"))
    with prefix.with_suffix(".csv").open() as f:
        rows = list(csv.DictReader(f))
    meta["kernels"] = len({r["kernel"] for r in rows})
    meta["samples"] = len(rows)
    meta["pmu_samples"] = sum(bool(r["pmu_cycles"]) for r in rows)
    prefix.with_suffix(".json").write_text(json.dumps(meta, indent=2)+"\n")
    print(prefix.with_suffix(".log").read_text().strip())
    print(f"raw={prefix.with_suffix('.csv')} samples={len(rows)}")
    raise SystemExit(run.returncode)


if __name__ == "__main__":
    main()
