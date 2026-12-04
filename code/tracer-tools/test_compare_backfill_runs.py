#!/usr/bin/env python3

import importlib.util
import json
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).with_name("compare_backfill_runs.py")
SPEC = importlib.util.spec_from_file_location("compare_backfill_runs", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class CompareBackfillRunsTest(unittest.TestCase):
    def test_summarize_row(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            summary_path = Path(temp_dir) / "summary.json"
            summary_path.write_text(
                json.dumps(
                    {
                        "backfill": {
                            "batches": 2,
                            "blocks": 64,
                            "batch_sizes": {"max": 32},
                            "duration_ns": {"p50": 4_000_000, "p95": 6_000_000},
                            "duration_ns_per_block": {"p50": 125_000, "p95": 187_500},
                            "total_duration_ns": 10_000_000,
                        }
                    }
                ),
                encoding="utf-8",
            )
            row = MODULE.summarize_row(
                {
                    "configuration": "avx-b32-w2",
                    "backend": "avx",
                    "batch_size": "32",
                    "workers": "2",
                    "start_unix": "100",
                    "end_unix": "110",
                    "summary_file": str(summary_path),
                    "status": "complete",
                }
            )
        self.assertEqual(row["blocks"], 64)
        self.assertEqual(row["batches"], 2)
        self.assertEqual(row["verified_blocks_per_second"], 6.4)
        self.assertAlmostEqual(row["verification_us_per_block"], 156.25)
        self.assertEqual(row["verification_p50_us_per_block"], 125)
        self.assertEqual(row["batch_p95_ms"], 6)

    def test_pair_backend_rows(self):
        common = {
            "batch_size": 32,
            "workers": 2,
            "batches": 3,
            "blocks": 96,
            "batch_max": 32,
            "batch_p95_ms": 6.0,
            "verification_p50_us_per_block": 100.0,
        }
        paired = MODULE.pair_backend_rows(
            [
                {
                    **common,
                    "backend": "blst",
                    "verification_us_per_block": 150.0,
                },
                {
                    **common,
                    "backend": "avx",
                    "verification_us_per_block": 50.0,
                    "verification_p50_us_per_block": 40.0,
                    "batch_p95_ms": 2.0,
                },
            ]
        )
        self.assertEqual(len(paired), 1)
        self.assertEqual(paired[0]["batch_size"], 32)
        self.assertEqual(paired[0]["verification_speedup"], 3.0)
        self.assertEqual(paired[0]["p50_verification_speedup"], 2.5)
        self.assertEqual(paired[0]["avx_p95_batch_ms"], 2.0)

    def test_load_rows_preserves_status_for_filtering(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            manifest = Path(temp_dir) / "manifest.tsv"
            manifest.write_text(
                "configuration\tstatus\n"
                "blst-b32-w2\tcomplete\n"
                "avx-b32-w2\tno_backfill_events\n",
                encoding="utf-8",
            )
            rows = MODULE.load_rows(manifest)
        self.assertEqual([row["status"] for row in rows], ["complete", "no_backfill_events"])

    def test_deduplicate_configurations_keeps_last_observation(self):
        rows = MODULE.deduplicate_configurations(
            [
                {"configuration": "avx-b64-w2", "blocks": 64},
                {"configuration": "blst-b64-w2", "blocks": 128},
                {"configuration": "avx-b64-w2", "blocks": 192},
            ]
        )
        self.assertEqual(len(rows), 2)
        self.assertEqual(rows[0]["blocks"], 192)


if __name__ == "__main__":
    unittest.main()
