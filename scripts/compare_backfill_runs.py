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
    duration_ns_per_block = backfill.get("duration_ns_per_block", {})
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
        "verification_p50_us_per_block": int(duration_ns_per_block.get("p50", 0)) / 1000,
        "verification_p95_us_per_block": int(duration_ns_per_block.get("p95", 0)) / 1000,
        "batch_p50_ms": int(backfill["duration_ns"]["p50"]) / 1_000_000,
        "batch_p95_ms": int(backfill["duration_ns"]["p95"]) / 1_000_000,
        "batch_max": int(backfill["batch_sizes"]["max"]),
        "status": row["status"],
    }


def pair_backend_rows(rows: list[dict[str, Any]]) -> list[dict[str, Any]]:
    grouped: dict[tuple[int, int], dict[str, dict[str, Any]]] = {}
    for row in rows:
        key = (int(row["batch_size"]), int(row["workers"]))
        grouped.setdefault(key, {})[str(row["backend"])] = row

    paired = []
    for (batch_size, workers), backends in sorted(grouped.items()):
        if "blst" not in backends or "avx" not in backends:
            continue
        blst = backends["blst"]
        avx = backends["avx"]
        blst_us = float(blst["verification_us_per_block"])
        avx_us = float(avx["verification_us_per_block"])
        blst_p50_us = float(blst["verification_p50_us_per_block"])
        avx_p50_us = float(avx["verification_p50_us_per_block"])
        paired.append(
            {
                "batch_size": batch_size,
                "workers": workers,
                "blst_batches": int(blst["batches"]),
                "avx_batches": int(avx["batches"]),
                "blst_blocks": int(blst["blocks"]),
                "avx_blocks": int(avx["blocks"]),
                "blst_max_actual_batch": int(blst["batch_max"]),
                "avx_max_actual_batch": int(avx["batch_max"]),
                "blst_verification_us_per_block": blst_us,
                "avx_verification_us_per_block": avx_us,
                "verification_speedup": blst_us / avx_us if avx_us else 0.0,
                "blst_p50_verification_us_per_block": blst_p50_us,
                "avx_p50_verification_us_per_block": avx_p50_us,
                "p50_verification_speedup": (
                    blst_p50_us / avx_p50_us if avx_p50_us else 0.0
                ),
                "blst_p95_batch_ms": float(blst["batch_p95_ms"]),
                "avx_p95_batch_ms": float(avx["batch_p95_ms"]),
            }
        )
    return paired


def deduplicate_configurations(rows: list[dict[str, Any]]) -> list[dict[str, Any]]:
    """Keep the last completed observation for each configuration name."""
    by_configuration: dict[str, dict[str, Any]] = {}
    for row in rows:
        by_configuration[str(row["configuration"])] = row
    return list(by_configuration.values())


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
        "| Configuration | Backend | Configured batch | Workers | Batches | Blocks | Blocks/s | Mean verify us/block | p50 verify us/block | p95 batch ms | Max actual batch | Status |",
        "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|",
    ]
    for row in rows:
        lines.append(
            "| {configuration} | {backend} | {batch_size} | {workers} | "
            "{batches} | {blocks} | {verified_blocks_per_second:.2f} | "
            "{verification_us_per_block:.2f} | "
            "{verification_p50_us_per_block:.2f} | {batch_p95_ms:.3f} | "
            "{batch_max} | {status} |".format(**row)
        )
    paired = pair_backend_rows(rows)
    if paired:
        lines.extend(
            [
                "",
                "## Paired backend comparison",
                "",
                "| Configured batch | Workers | blst batches/blocks | AVX batches/blocks | blst/AVX mean us/block | Mean speedup | blst/AVX p50 us/block | p50 speedup | blst/AVX p95 batch ms |",
                "|---:|---:|---:|---:|---:|---:|---:|---:|---:|",
            ]
        )
        for row in paired:
            lines.append(
                "| {batch_size} | {workers} | {blst_batches}/{blst_blocks} | "
                "{avx_batches}/{avx_blocks} | "
                "{blst_verification_us_per_block:.2f}/"
                "{avx_verification_us_per_block:.2f} | "
                "{verification_speedup:.2f}x | "
                "{blst_p50_verification_us_per_block:.2f}/"
                "{avx_p50_verification_us_per_block:.2f} | "
                "{p50_verification_speedup:.2f}x | "
                "{blst_p95_batch_ms:.3f}/{avx_p95_batch_ms:.3f} |".format(**row)
            )
    lines.append("")
    path.write_text("\n".join(lines), encoding="utf-8")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "run_roots",
        nargs="+",
        type=Path,
        help="one or more backfill matrix run directories",
    )
    parser.add_argument(
        "--output-dir",
        type=Path,
        help="output directory (defaults to the first run directory)",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    output_dir = args.output_dir or args.run_roots[0]
    rows = []
    for run_root in args.run_roots:
        manifest = run_root / "manifest.tsv"
        if not manifest.is_file():
            print(f"missing manifest: {manifest}", file=sys.stderr)
            return 2
        for manifest_row in load_rows(manifest):
            if manifest_row.get("status") != "complete":
                continue
            summary_path = Path(manifest_row.get("summary_file", ""))
            if not summary_path.is_file():
                continue
            rows.append(summarize_row(manifest_row))
    rows = deduplicate_configurations(rows)
    output_dir.mkdir(parents=True, exist_ok=True)
    write_csv(output_dir / "comparison.csv", rows)
    write_csv(output_dir / "backend_speedups.csv", pair_backend_rows(rows))
    write_markdown(output_dir / "comparison.md", rows)
    print(f"wrote backfill comparison for {len(rows)} configurations to {output_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
