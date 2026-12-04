#!/usr/bin/env python3

import importlib.util
import json
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).with_name("analyze_pending_recovery.py")
SPEC = importlib.util.spec_from_file_location("analyze_pending_recovery", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class AnalyzePendingRecoveryTest(unittest.TestCase):
    def write_trace(self, root: Path, name: str, sizes: list[int]) -> Path:
        release_ns = 10_000_000_000
        events = [
            {
                "schema": 1,
                "kind": "recovery_block_delay",
                "time_unix_ns": release_ns,
                "duration_ns": 48_000_000_000,
                "outcome": "released",
            }
        ]
        events.extend(
            {
                "schema": 1,
                "kind": "pending_attestation_batch",
                "time_unix_ns": release_ns + (index + 1) * 1_000_000_000,
                "items": size,
                "outcome": "valid",
            }
            for index, size in enumerate(sizes)
        )
        path = root / name
        path.write_text("".join(json.dumps(event) + "\n" for event in events))
        return path

    def test_multiple_runs(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            root = Path(temp_dir)
            first = self.write_trace(root, "first.jsonl", [8, 872])
            second = self.write_trace(root, "second.jsonl", [873, 874])
            summary = MODULE.summarize([first, second], 30)
        aggregate = summary["aggregate"]
        self.assertEqual(aggregate["calls"], 4)
        self.assertEqual(aggregate["inputs"], 2627)
        self.assertEqual(aggregate["calls_ge_128"], 3)
        self.assertEqual(aggregate["size_p50"], 872)
        self.assertEqual(aggregate["size_p95"], 874)
        self.assertEqual(aggregate["outcomes"], {"valid": 4})


if __name__ == "__main__":
    unittest.main()
