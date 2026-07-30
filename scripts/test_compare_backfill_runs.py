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
        self.assertEqual(row["batch_p95_ms"], 6)


if __name__ == "__main__":
    unittest.main()
