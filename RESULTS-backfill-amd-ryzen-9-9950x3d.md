# Prysm Mainnet Checkpoint-Backfill Results

This document records the checkpoint-backfill experiment used in the AVXPoS
paper. The experiment ran on an AMD Ryzen 9 9950X3D (16 cores, 32 hardware
threads) with CPU boost disabled. Prysm connected to Ethereum mainnet through a
fresh checkpoint-synced database and a local Geth execution client.

## Method

Prysm's backfill verifier creates one `SignatureBatch` entry for every
historical proposer block. Each entry has a distinct signing root, so the final
call exercises `VerifyMultipleSignatures` rather than equal-message
aggregation.

For each configured range size, the `blst` and AVXPoS runs used database clones
derived from the same checkpoint and with the same historical backfill origin.
Both used two backfill workers. The trace duration wraps the complete backfill
verifier, including `SignatureBatch` construction and the final backend call,
but excludes peer download and database insertion.

The table reports both the aggregate mean (total verifier time divided by
verified blocks) and the median of the per-batch time normalized by that
batch's actual block count. Missed proposal slots can make the actual batch
slightly smaller than the configured range.

## Results

| Configured range | Backend | Batches / blocks | Actual p50 / max | Mean us/block | p50 us/block | p95 us/block |
|---:|---|---:|---:|---:|---:|---:|
| 32 | `blst` | 49 / 1,559 | 32 / 32 | 68.13 | 65.56 | 80.17 |
| 32 | AVXPoS | 34 / 1,083 | 32 / 32 | 55.78 | 49.68 | 58.62 |
| 64 | `blst` | 25 / 1,590 | 64 / 64 | 50.81 | 48.17 | 62.44 |
| 64 | AVXPoS | 32 / 2,036 | 64 / 64 | 30.55 | 30.38 | 35.39 |
| 128 | `blst` | 16 / 2,036 | 127 / 128 | 40.16 | 36.29 | 59.95 |
| 128 | AVXPoS | 28 / 3,562 | 127 / 128 | 20.23 | 20.07 | 23.08 |

| Configured range | Mean speedup | p50 speedup |
|---:|---:|---:|
| 32 | 1.22x | 1.32x |
| 64 | 1.66x | 1.59x |
| 128 | 1.98x | 1.81x |

All 184 recorded backfill batches were valid. The result establishes a
production recovery workload with batches up to 128 distinct messages. It does
not establish a network-throughput improvement: peer selection and response
latency differed across the independent live runs, so downloaded blocks per
second is not used as a backend metric.

## Mainnet range limit

Ethereum mainnet's Deneb configuration sets `MAX_REQUEST_BLOCKS_DENEB=128`.
Consequently, configured backfill ranges of 512 and 1000 do not produce valid
`BeaconBlocksByRange` responses from conforming peers. We attempted the 512
configuration, observed no backfill-verifier events, identified the protocol
limit, and excluded 512 and 1000 from the result rather than treating retry
traffic as a workload.

This limits the paper's workload claim deliberately: checkpoint backfill
supports the measured 128-item point, while the paper's 512- and 1000-item
`VerifyMultipleSignatures` results remain capacity-oriented scale sweeps for
other bulk-verification applications.

## Raw output

The experiment host retains the privacy-preserving JSONL traces, per-run
summaries, manifests, and a consolidated comparison under:

```text
/home/lgq/mainnet-trace/runs/backfill-paper-20260731-measured
/home/lgq/mainnet-trace/runs/backfill-paper-20260731-avx64-retry
/home/lgq/mainnet-trace/runs/backfill-paper-20260731-remaining
/home/lgq/mainnet-trace/runs/backfill-paper-20260731-consolidated
```

The consolidated `comparison.md`, `comparison.csv`, and
`backend_speedups.csv` can be regenerated with
`scripts/analyze_bls_trace.py` and `scripts/compare_backfill_runs.py`.
