#!/usr/bin/env python3
"""Summarize controlled pending-attestation recovery traces."""

from __future__ import annotations

import argparse
import json
import math
import sys
from collections import Counter
from pathlib import Path
from typing import Any


def percentile(values: list[int], q: float) -> int:
    if not values:
        return 0
    ordered = sorted(values)
    return ordered[max(0, math.ceil(q * len(ordered)) - 1)]


def load_trace(path: Path) -> list[dict[str, Any]]:
    events: list[dict[str, Any]] = []
    with path.open("r", encoding="utf-8") as trace_file:
        for line_number, line in enumerate(trace_file, 1):
            if not line.strip():
                continue
            try:
                event = json.loads(line)
            except json.JSONDecodeError as exc:
                raise ValueError(f"{path}:{line_number}: {exc}") from exc
            if not isinstance(event, dict) or event.get("schema") != 1:
                raise ValueError(f"{path}:{line_number}: unsupported event")
            events.append(event)
    return events


def summarize_trace(path: Path, window_seconds: int) -> dict[str, Any]:
    events = load_trace(path)
    releases = [event for event in events if event.get("kind") == "recovery_block_delay"]
    if len(releases) != 1:
        raise ValueError(f"{path}: expected one recovery_block_delay event, found {len(releases)}")
    release = releases[0]
    release_ns = int(release.get("time_unix_ns", 0))
    end_ns = release_ns + window_seconds * 1_000_000_000
    calls = [
        event
        for event in events
        if event.get("kind") == "pending_attestation_batch"
        and release_ns <= int(event.get("time_unix_ns", 0)) <= end_ns
    ]
    sizes = [int(event.get("items", 0)) for event in calls]
    offsets = [
        (int(event.get("time_unix_ns", 0)) - release_ns) / 1_000_000_000
        for event in calls
    ]
    return {
        "trace": str(path),
        "hold_seconds": int(release.get("duration_ns", 0)) / 1_000_000_000,
        "calls": len(calls),
        "inputs": sum(sizes),
        "sizes": sizes,
        "calls_ge_128": sum(size >= 128 for size in sizes),
        "last_call_seconds": max(offsets, default=0.0),
        "outcomes": dict(Counter(str(event.get("outcome", "unknown")) for event in calls)),
    }


def summarize(paths: list[Path], window_seconds: int) -> dict[str, Any]:
    runs = [summarize_trace(path, window_seconds) for path in paths]
    sizes = [size for run in runs for size in run["sizes"]]
    return {
        "schema": 1,
        "window_seconds": window_seconds,
        "runs": runs,
        "aggregate": {
            "runs": len(runs),
            "calls": sum(run["calls"] for run in runs),
            "inputs": sum(sizes),
            "size_p50": percentile(sizes, 0.50),
            "size_p95": percentile(sizes, 0.95),
            "size_max": max(sizes, default=0),
            "calls_ge_128": sum(size >= 128 for size in sizes),
            "last_call_min_seconds": min(
                (run["last_call_seconds"] for run in runs), default=0.0
            ),
            "last_call_max_seconds": max(
                (run["last_call_seconds"] for run in runs), default=0.0
            ),
            "outcomes": dict(
                sum((Counter(run["outcomes"]) for run in runs), Counter())
            ),
        },
    }


def write_markdown(path: Path, summary: dict[str, Any]) -> None:
    lines = [
        "# Pending-attestation recovery trace",
        "",
        "| Run | VMS calls | Inputs | Calls >=128 | Last call (s) |",
        "|---:|---:|---:|---:|---:|",
    ]
    for index, run in enumerate(summary["runs"], 1):
        lines.append(
            f"| {index} | {run['calls']} | {run['inputs']} | "
            f"{run['calls_ge_128']} | {run['last_call_seconds']:.2f} |"
        )
    aggregate = summary["aggregate"]
    lines.extend(
        [
            f"| **All** | **{aggregate['calls']}** | **{aggregate['inputs']}** | "
            f"**{aggregate['calls_ge_128']}** | "
            f"**{aggregate['last_call_max_seconds']:.2f}** |",
            "",
            f"Batch-size p50/p95/max: {aggregate['size_p50']}/"
            f"{aggregate['size_p95']}/{aggregate['size_max']}.",
            "",
            f"Outcomes: `{json.dumps(aggregate['outcomes'], sort_keys=True)}`.",
            "",
        ]
    )
    path.write_text("\n".join(lines), encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("traces", nargs="+", type=Path)
    parser.add_argument("--window-seconds", type=int, default=30)
    parser.add_argument("--output-dir", type=Path, default=Path("out/pending_recovery"))
    args = parser.parse_args()
    missing = [path for path in args.traces if not path.is_file()]
    if missing:
        print(f"missing trace file(s): {', '.join(map(str, missing))}", file=sys.stderr)
        return 2
    try:
        summary = summarize(args.traces, args.window_seconds)
    except ValueError as exc:
        print(exc, file=sys.stderr)
        return 2
    args.output_dir.mkdir(parents=True, exist_ok=True)
    (args.output_dir / "summary.json").write_text(
        json.dumps(summary, indent=2, sort_keys=True) + "\n", encoding="utf-8"
    )
    write_markdown(args.output_dir / "summary.md", summary)
    print(f"wrote recovery summary to {args.output_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
