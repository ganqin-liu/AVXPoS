#!/usr/bin/env python3
import argparse
import csv
import statistics
from collections import defaultdict
from pathlib import Path


def parse_args():
    parser = argparse.ArgumentParser()
    parser.add_argument("inputs", nargs="+", type=Path)
    parser.add_argument("--output", required=True, type=Path)
    return parser.parse_args()


def main():
    args = parse_args()
    samples = defaultdict(list)

    for path in args.inputs:
        with path.open(newline="", encoding="utf-8") as source:
            for row in csv.DictReader(source):
                key = (
                    row["backend"],
                    int(row["batch_size"]),
                    int(row["signers_per_set"]),
                )
                samples[key].append(float(row["ns_per_batch"]))

    configurations = sorted(
        {(batch, signers) for _, batch, signers in samples},
        key=lambda item: (item[1], item[0]),
    )
    lines = [
        "# Lighthouse SignatureSet benchmark",
        "",
        "| Batch | Signers/set | blst median (ms) | AVXPoS median (ms) | Speedup |",
        "| ---: | ---: | ---: | ---: | ---: |",
    ]
    for batch, signers in configurations:
        blst = samples.get(("blst", batch, signers), [])
        avxpos = samples.get(("avxpos", batch, signers), [])
        if not blst or not avxpos:
            continue
        blst_median = statistics.median(blst)
        avxpos_median = statistics.median(avxpos)
        lines.append(
            f"| {batch} | {signers} | {blst_median / 1e6:.3f} | "
            f"{avxpos_median / 1e6:.3f} | {blst_median / avxpos_median:.2f}× |"
        )

    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text("\n".join(lines) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
