#!/usr/bin/env python3
"""Compare completed Prysm checkpoint-backfill trace configurations."""

from __future__ import annotations

import argparse
import csv
import json
import sys
from pathlib import Path
from typing import Any


def load_rows(manifest: Path) -> list[dict[str, str]]:
    with manifest.open("r", encoding="utf-8", newline="") as source:
        return list(csv.DictReader(source, delimiter="\t"))


def summarize_row(row: dict[str, str]) -> dict[str, Any]:
    summary_path = Path(row["summary_file"])
    summary = json.loads(summary_path.read_text(encoding="utf-8"))
    backfill = summary["backfill"]
    elapsed_seconds = max(0, int(row["end_unix"]) - int(row["start_unix"]))
    blocks = int(backfill["blocks"])
    verification_ns = int(backfill["total_duration_ns"])
    return {
        "configuration": row["configuration"],
        "backend": row["backend"],
        "batch_size": int(row["batch_size"]),
        "workers": int(row["workers"]),
        "elapsed_seconds": elapsed_seconds,
        "batches": int(backfill["batches"]),
        "blocks": blocks,
        "verified_blocks_per_second": blocks / elapsed_seconds if elapsed_seconds else 0.0,
        "verification_seconds": verification_ns / 1_000_000_000,
        "verification_us_per_block": verification_ns / blocks / 1000 if blocks else 0.0,
        "batch_p50_ms": int(backfill["duration_ns"]["p50"]) / 1_000_000,
        "batch_p95_ms": int(backfill["duration_ns"]["p95"]) / 1_000_000,
        "batch_max": int(backfill["batch_sizes"]["max"]),
        "status": row["status"],
    }


def write_csv(path: Path, rows: list[dict[str, Any]]) -> None:
    if not rows:
        return
    with path.open("w", encoding="utf-8", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


def write_markdown(path: Path, rows: list[dict[str, Any]]) -> None:
    lines = [
        "# Prysm Checkpoint Backfill Comparison",
        "",
        "Rows are independent network observations from the same frozen checkpoint database.",
        "Verified blocks/s includes successfully verified responses and should be interpreted",
        "together with batch counts and peer/network variability.",
        "",
        "| Configuration | Backend | Configured batch | Workers | Batches | Blocks | Blocks/s | Verify us/block | p95 batch ms | Max actual batch | Status |",
        "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|",
    ]
    for row in rows:
        lines.append(
            "| {configuration} | {backend} | {batch_size} | {workers} | "
            "{batches} | {blocks} | {verified_blocks_per_second:.2f} | "
            "{verification_us_per_block:.2f} | {batch_p95_ms:.3f} | "
            "{batch_max} | {status} |".format(**row)
        )
    lines.append("")
    path.write_text("\n".join(lines), encoding="utf-8")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run_root", type=Path, help="backfill matrix run directory")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    manifest = args.run_root / "manifest.tsv"
    if not manifest.is_file():
        print(f"missing manifest: {manifest}", file=sys.stderr)
        return 2
    rows = []
    for manifest_row in load_rows(manifest):
        summary_path = Path(manifest_row.get("summary_file", ""))
        if not summary_path.is_file():
            continue
        rows.append(summarize_row(manifest_row))
    write_csv(args.run_root / "comparison.csv", rows)
    write_markdown(args.run_root / "comparison.md", rows)
    print(f"wrote backfill comparison for {len(rows)} configurations to {args.run_root}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
