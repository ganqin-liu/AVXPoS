#!/usr/bin/env python3

import importlib.util
import json
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).with_name("analyze_bls_trace.py")
SPEC = importlib.util.spec_from_file_location("analyze_bls_trace", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class AnalyzeBLSTraceTest(unittest.TestCase):
    def test_summary_and_thresholds(self):
        events = [
            {
                "schema": 1,
                "time_unix_ns": (MODULE.MAINNET_GENESIS_TIME + 24) * 1_000_000_000,
                "kind": "gossip_batch",
                "backend": "blst",
                "flush_reason": "timer",
                "outcome": "valid",
                "requests": 3,
                "before_dedup": 60,
                "after_dedup": 58,
                "after_aggregation": 50,
                "duration_ns": 1000,
                "description_counts": {"attestation": 60},
            },
            {
                "schema": 1,
                "time_unix_ns": (MODULE.MAINNET_GENESIS_TIME + 25) * 1_000_000_000,
                "kind": "bls_api",
                "api": "verify_multiple_signatures",
                "backend": "blst",
                "items": 50,
                "public_keys": 50,
                "duration_ns": 2000,
                "outcome": "valid",
            },
            {
                "schema": 1,
                "time_unix_ns": (MODULE.MAINNET_GENESIS_TIME + 26) * 1_000_000_000,
                "kind": "bls_api",
                "api": "verify_multiple_signatures",
                "backend": "blst",
                "items": 1000,
                "public_keys": 1000,
                "duration_ns": 4000,
                "outcome": "valid",
            },
            {
                "schema": 1,
                "time_unix_ns": (MODULE.MAINNET_GENESIS_TIME + 27) * 1_000_000_000,
                "kind": "backfill_batch",
                "api": "verify_multiple_signatures",
                "backend": "blst",
                "source": "checkpoint_backfill",
                "items": 32,
                "public_keys": 32,
                "unique_messages": 32,
                "duration_ns": 8000,
                "outcome": "valid",
            },
            {
                "schema": 1,
                "time_unix_ns": (MODULE.MAINNET_GENESIS_TIME + 28) * 1_000_000_000,
                "kind": "tracer_stats",
                "backend": "blst",
                "dropped_events": 2,
            },
        ]
        summary, series, slots = MODULE.summarize(
            events, malformed=1, genesis_time=MODULE.MAINNET_GENESIS_TIME
        )
        self.assertEqual(summary["events"], 5)
        self.assertEqual(summary["malformed_lines"], 1)
        self.assertEqual(summary["dropped_events"], 2)
        self.assertEqual(summary["gossip"]["after_aggregation"]["p50"], 50)
        api = summary["apis"]["verify_multiple_signatures"]
        self.assertEqual(api["calls"], 2)
        self.assertEqual(api["items"], 1050)
        self.assertEqual(api["thresholds"]["1000"]["calls"], 1)
        self.assertAlmostEqual(api["thresholds"]["1000"]["item_fraction"], 1000 / 1050)
        self.assertEqual(series["gossip:before_dedup"], [60])
        self.assertEqual(slots[2]["calls"], 2)
        self.assertEqual(summary["slots"]["slots"], 1)
        self.assertEqual(summary["slots"]["duration_ns"]["p50"], 6000)
        self.assertEqual(summary["slots"]["total_duration_ns"], 6000)
        self.assertEqual(summary["backfill"]["batches"], 1)
        self.assertEqual(summary["backfill"]["blocks"], 32)
        self.assertEqual(summary["backfill"]["batch_sizes"]["p50"], 32)
        self.assertEqual(summary["backfill"]["duration_ns_per_block"]["p50"], 250)
        self.assertEqual(summary["backfill"]["total_duration_ns"], 8000)
        self.assertEqual(series["backfill:batch_size"], [32])

    def test_load_events_skips_malformed_lines(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            path = Path(temp_dir) / "trace.jsonl"
            path.write_text(
                json.dumps({"schema": 1, "kind": "bls_api"}) + "\nnot-json\n",
                encoding="utf-8",
            )
            events, malformed = MODULE.load_events([path])
        self.assertEqual(len(events), 1)
        self.assertEqual(malformed, 1)


if __name__ == "__main__":
    unittest.main()
