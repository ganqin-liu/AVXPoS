#!/usr/bin/env python3
"""Summarize anonymous Prysm BLS JSONL traces using only the Python stdlib."""

from __future__ import annotations

import argparse
import csv
import json
import math
import sys
from collections import Counter, defaultdict
from pathlib import Path
from typing import Any, Iterable

MAINNET_GENESIS_TIME = 1606824023
SLOT_SECONDS = 12
THRESHOLDS = (50, 128, 512, 1000)


def percentile(values: Iterable[int | float], q: float) -> int | float:
    ordered = sorted(values)
    if not ordered:
        return 0
    index = max(0, math.ceil(len(ordered) * q) - 1)
    return ordered[min(index, len(ordered) - 1)]


def distribution(values: list[int]) -> dict[str, int]:
    return {
        "count": len(values),
        "min": min(values, default=0),
        "p50": int(percentile(values, 0.50)),
        "p90": int(percentile(values, 0.90)),
        "p95": int(percentile(values, 0.95)),
        "p99": int(percentile(values, 0.99)),
        "max": max(values, default=0),
    }


def load_events(paths: list[Path], strict: bool = False) -> tuple[list[dict[str, Any]], int]:
    events: list[dict[str, Any]] = []
    malformed = 0
    for path in paths:
        with path.open("r", encoding="utf-8") as trace_file:
            for line_number, line in enumerate(trace_file, start=1):
                if not line.strip():
                    continue
                try:
                    event = json.loads(line)
                except json.JSONDecodeError as exc:
                    malformed += 1
                    if strict:
                        raise ValueError(f"{path}:{line_number}: {exc}") from exc
                    continue
                if not isinstance(event, dict) or event.get("schema") != 1:
                    malformed += 1
                    if strict:
                        raise ValueError(f"{path}:{line_number}: unsupported event")
                    continue
                events.append(event)
    return events, malformed


def threshold_summary(sizes: list[int]) -> dict[str, dict[str, float | int]]:
    total_calls = len(sizes)
    total_items = sum(sizes)
    result: dict[str, dict[str, float | int]] = {}
    for threshold in THRESHOLDS:
        matching = [size for size in sizes if size >= threshold]
        matching_items = sum(matching)
        result[str(threshold)] = {
            "calls": len(matching),
            "call_fraction": len(matching) / total_calls if total_calls else 0.0,
            "items": matching_items,
            "item_fraction": matching_items / total_items if total_items else 0.0,
        }
    return result


def summarize(
    events: list[dict[str, Any]],
    malformed: int,
    genesis_time: int,
) -> tuple[dict[str, Any], dict[str, list[int]], dict[int, dict[str, int]]]:
    kinds = Counter(str(event.get("kind", "")) for event in events)
    backends = Counter(str(event.get("backend", "")) for event in events if event.get("backend"))
    outcomes = Counter(str(event.get("outcome", "")) for event in events if event.get("outcome"))
    dropped = sum(int(event.get("dropped_events", 0)) for event in events)
    timestamps = [int(event["time_unix_ns"]) for event in events if event.get("time_unix_ns")]

    api_groups: dict[str, dict[str, Any]] = defaultdict(
        lambda: {
            "sizes": [],
            "public_keys": [],
            "durations_ns": [],
            "outcomes": Counter(),
        }
    )
    cdf_series: dict[str, list[int]] = defaultdict(list)
    slots: dict[int, dict[str, int]] = defaultdict(
        lambda: {"calls": 0, "items": 0, "duration_ns": 0}
    )

    for event in events:
        if event.get("kind") != "bls_api":
            continue
        api = str(event.get("api", "unknown"))
        size = int(event.get("items", 0))
        api_groups[api]["sizes"].append(size)
        api_groups[api]["public_keys"].append(int(event.get("public_keys", 0)))
        api_groups[api]["durations_ns"].append(int(event.get("duration_ns", 0)))
        api_groups[api]["outcomes"][str(event.get("outcome", "unknown"))] += 1
        cdf_series[f"api:{api}"].append(size)

        timestamp_ns = int(event.get("time_unix_ns", 0))
        timestamp_seconds = timestamp_ns // 1_000_000_000
        if timestamp_seconds >= genesis_time:
            slot = (timestamp_seconds - genesis_time) // SLOT_SECONDS
            slots[slot]["calls"] += 1
            slots[slot]["items"] += size
            slots[slot]["duration_ns"] += int(event.get("duration_ns", 0))

    gossip_events = [event for event in events if event.get("kind") == "gossip_batch"]
    gossip = {
        "batches": len(gossip_events),
        "requests": distribution([int(event.get("requests", 0)) for event in gossip_events]),
        "before_dedup": distribution([int(event.get("before_dedup", 0)) for event in gossip_events]),
        "after_dedup": distribution([int(event.get("after_dedup", 0)) for event in gossip_events]),
        "after_aggregation": distribution(
            [int(event.get("after_aggregation", 0)) for event in gossip_events]
        ),
        "queue_wait_p50_ns": distribution(
            [int(event.get("queue_wait_p50_ns", 0)) for event in gossip_events]
        ),
        "queue_wait_p95_ns": distribution(
            [int(event.get("queue_wait_p95_ns", 0)) for event in gossip_events]
        ),
        "duration_ns": distribution([int(event.get("duration_ns", 0)) for event in gossip_events]),
        "flush_reasons": dict(Counter(str(event.get("flush_reason", "")) for event in gossip_events)),
        "outcomes": dict(Counter(str(event.get("outcome", "")) for event in gossip_events)),
        "description_counts": dict(
            sum(
                (
                    Counter(
                        {
                            str(key): int(value)
                            for key, value in event.get("description_counts", {}).items()
                        }
                    )
                    for event in gossip_events
                ),
                Counter(),
            )
        ),
    }
    cdf_series["gossip:before_dedup"] = [
        int(event.get("before_dedup", 0)) for event in gossip_events
    ]
    cdf_series["gossip:after_dedup"] = [
        int(event.get("after_dedup", 0)) for event in gossip_events
    ]
    cdf_series["gossip:after_aggregation"] = [
        int(event.get("after_aggregation", 0)) for event in gossip_events
    ]

    backfill_events = [event for event in events if event.get("kind") == "backfill_batch"]
    backfill_sizes = [int(event.get("items", 0)) for event in backfill_events]
    backfill_durations = [int(event.get("duration_ns", 0)) for event in backfill_events]
    backfill_duration_per_block = [
        duration // size
        for duration, size in zip(backfill_durations, backfill_sizes)
        if size > 0
    ]
    backfill = {
        "batches": len(backfill_events),
        "blocks": sum(backfill_sizes),
        "batch_sizes": distribution(backfill_sizes),
        "duration_ns": distribution(backfill_durations),
        "duration_ns_per_block": distribution(backfill_duration_per_block),
        "total_duration_ns": sum(backfill_durations),
        "outcomes": dict(
            Counter(str(event.get("outcome", "unknown")) for event in backfill_events)
        ),
        "sources": dict(
            Counter(str(event.get("source", "unknown")) for event in backfill_events)
        ),
    }
    cdf_series["backfill:batch_size"] = backfill_sizes

    api_summary: dict[str, Any] = {}
    for api, group in sorted(api_groups.items()):
        api_summary[api] = {
            "calls": len(group["sizes"]),
            "items": sum(group["sizes"]),
            "sizes": distribution(group["sizes"]),
            "public_keys": distribution(group["public_keys"]),
            "duration_ns": distribution(group["durations_ns"]),
            "total_duration_ns": sum(group["durations_ns"]),
            "outcomes": dict(group["outcomes"]),
        }
        if api == "verify_multiple_signatures":
            api_summary[api]["thresholds"] = threshold_summary(group["sizes"])

    fallback_events = [
        event for event in events if event.get("kind") in ("fallback", "gossip_fallback")
    ]
    fallback = {
        "events": len(fallback_events),
        "items": sum(int(event.get("items", 0)) for event in fallback_events),
        "checks": sum(int(event.get("fallback_checks", 0)) for event in fallback_events),
        "invalid_items": sum(int(event.get("invalid_items", 0)) for event in fallback_events),
        "duration_ns": distribution(
            [int(event.get("duration_ns", 0)) for event in fallback_events]
        ),
        "outcomes": dict(Counter(str(event.get("outcome", "")) for event in fallback_events)),
    }

    slot_durations = [values["duration_ns"] for values in slots.values()]
    slot_summary = {
        "slots": len(slots),
        "duration_ns": distribution(slot_durations),
        "total_duration_ns": sum(slot_durations),
        "slot_interval_ns": SLOT_SECONDS * 1_000_000_000,
    }

    summary = {
        "schema": 1,
        "events": len(events),
        "malformed_lines": malformed,
        "dropped_events": dropped,
        "first_time_unix_ns": min(timestamps, default=0),
        "last_time_unix_ns": max(timestamps, default=0),
        "kinds": dict(kinds),
        "backends": dict(backends),
        "outcomes": dict(outcomes),
        "gossip": gossip,
        "backfill": backfill,
        "apis": api_summary,
        "slots": slot_summary,
        "fallback": fallback,
    }
    return summary, dict(cdf_series), dict(slots)


def write_cdf(path: Path, series: dict[str, list[int]]) -> None:
    with path.open("w", encoding="utf-8", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(
            ["series", "size", "calls", "call_cdf", "items", "item_cdf"]
        )
        for name, values in sorted(series.items()):
            counts = Counter(values)
            total_calls = sum(counts.values())
            total_items = sum(size * calls for size, calls in counts.items())
            cumulative_calls = 0
            cumulative_items = 0
            for size in sorted(counts):
                calls = counts[size]
                items = size * calls
                cumulative_calls += calls
                cumulative_items += items
                writer.writerow(
                    [
                        name,
                        size,
                        calls,
                        cumulative_calls / total_calls if total_calls else 0,
                        items,
                        cumulative_items / total_items if total_items else 0,
                    ]
                )


def write_slots(path: Path, slots: dict[int, dict[str, int]], genesis_time: int) -> None:
    with path.open("w", encoding="utf-8", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(["slot", "slot_start_unix", "calls", "items", "duration_ns"])
        for slot, values in sorted(slots.items()):
            writer.writerow(
                [
                    slot,
                    genesis_time + slot * SLOT_SECONDS,
                    values["calls"],
                    values["items"],
                    values["duration_ns"],
                ]
            )


def write_backfill_batches(path: Path, events: list[dict[str, Any]]) -> None:
    with path.open("w", encoding="utf-8", newline="") as output:
        writer = csv.writer(output)
        writer.writerow(
            [
                "time_unix_ns",
                "backend",
                "source",
                "blocks",
                "unique_messages",
                "duration_ns",
                "outcome",
                "error_class",
            ]
        )
        for event in events:
            if event.get("kind") != "backfill_batch":
                continue
            writer.writerow(
                [
                    int(event.get("time_unix_ns", 0)),
                    str(event.get("backend", "")),
                    str(event.get("source", "")),
                    int(event.get("items", 0)),
                    int(event.get("unique_messages", 0)),
                    int(event.get("duration_ns", 0)),
                    str(event.get("outcome", "")),
                    str(event.get("error_class", "")),
                ]
            )


def write_markdown(path: Path, summary: dict[str, Any]) -> None:
    lines = [
        "# Prysm BLS Trace Summary",
        "",
        f"- Events: {summary['events']}",
        f"- Malformed lines: {summary['malformed_lines']}",
        f"- Dropped events: {summary['dropped_events']}",
        f"- Backends: `{json.dumps(summary['backends'], sort_keys=True)}`",
        "",
        "## Per-slot BLS API time",
        "",
        f"- Slots: {summary['slots']['slots']}",
        f"- Duration p50: {summary['slots']['duration_ns']['p50'] / 1_000_000:.3f} ms "
        f"({summary['slots']['duration_ns']['p50'] / summary['slots']['slot_interval_ns']:.3%} of a slot)",
        f"- Duration p95: {summary['slots']['duration_ns']['p95'] / 1_000_000:.3f} ms "
        f"({summary['slots']['duration_ns']['p95'] / summary['slots']['slot_interval_ns']:.3%} of a slot)",
        f"- Duration p99: {summary['slots']['duration_ns']['p99'] / 1_000_000:.3f} ms "
        f"({summary['slots']['duration_ns']['p99'] / summary['slots']['slot_interval_ns']:.3%} of a slot)",
        "",
        "## Gossip batches",
        "",
        f"- Batches: {summary['gossip']['batches']}",
        f"- Flush reasons: `{json.dumps(summary['gossip']['flush_reasons'], sort_keys=True)}`",
        f"- Outcomes: `{json.dumps(summary['gossip']['outcomes'], sort_keys=True)}`",
        f"- Before dedup: `{json.dumps(summary['gossip']['before_dedup'], sort_keys=True)}`",
        f"- After aggregation: `{json.dumps(summary['gossip']['after_aggregation'], sort_keys=True)}`",
        "",
        "## Checkpoint backfill",
        "",
        f"- Batches: {summary['backfill']['batches']}",
        f"- Blocks: {summary['backfill']['blocks']}",
        f"- Outcomes: `{json.dumps(summary['backfill']['outcomes'], sort_keys=True)}`",
        f"- Batch sizes: `{json.dumps(summary['backfill']['batch_sizes'], sort_keys=True)}`",
        f"- Total verification time: {summary['backfill']['total_duration_ns'] / 1_000_000_000:.6f} s",
        "",
        "## BLS APIs",
        "",
        "| API | Calls | Items | Size p50 | Size p95 | Size p99 | Duration p95 (us) |",
        "|---|---:|---:|---:|---:|---:|---:|",
    ]
    for api, values in summary["apis"].items():
        lines.append(
            "| {api} | {calls} | {items} | {p50} | {p95} | {p99} | {duration:.3f} |".format(
                api=api,
                calls=values["calls"],
                items=values["items"],
                p50=values["sizes"]["p50"],
                p95=values["sizes"]["p95"],
                p99=values["sizes"]["p99"],
                duration=values["duration_ns"]["p95"] / 1000,
            )
        )
    lines.extend(
        [
            "",
            "## Fallback",
            "",
            f"- Events: {summary['fallback']['events']}",
            f"- Checks: {summary['fallback']['checks']}",
            f"- Invalid items: {summary['fallback']['invalid_items']}",
            "",
        ]
    )
    path.write_text("\n".join(lines), encoding="utf-8")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("traces", nargs="+", type=Path, help="JSONL trace files")
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=Path("out/mainnet_trace"),
        help="directory for summary.json, summary.md, and CSV files",
    )
    parser.add_argument(
        "--genesis-time",
        type=int,
        default=MAINNET_GENESIS_TIME,
        help="network genesis Unix time used to derive 12-second slot buckets",
    )
    parser.add_argument("--strict", action="store_true", help="fail on malformed lines")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    missing = [path for path in args.traces if not path.is_file()]
    if missing:
        print(f"missing trace file(s): {', '.join(map(str, missing))}", file=sys.stderr)
        return 2
    events, malformed = load_events(args.traces, strict=args.strict)
    summary, cdf_series, slots = summarize(events, malformed, args.genesis_time)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    (args.output_dir / "summary.json").write_text(
        json.dumps(summary, indent=2, sort_keys=True) + "\n",
        encoding="utf-8",
    )
    write_markdown(args.output_dir / "summary.md", summary)
    write_cdf(args.output_dir / "batch_size_cdf.csv", cdf_series)
    write_slots(args.output_dir / "slot_timeseries.csv", slots, args.genesis_time)
    write_backfill_batches(args.output_dir / "backfill_batches.csv", events)
    print(f"wrote trace summary to {args.output_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
