# Prysm BLS Trace Summary

- Events: 286558
- Malformed lines: 0
- Dropped events: 0
- Backends: `{"blst": 286558}`

## Per-slot BLS API time

- Slots: 307
- Duration p50: 567.653 ms (4.730% of a slot)
- Duration p95: 727.533 ms (6.063% of a slot)
- Duration p99: 877.159 ms (7.310% of a slot)

## Gossip batches

- Batches: 94744
- Flush reasons: `{"timer": 94744}`
- Outcomes: `{"valid": 94744}`
- Before dedup: `{"count": 94744, "max": 283, "min": 1, "p50": 2, "p90": 6, "p95": 11, "p99": 39}`
- After aggregation: `{"count": 94744, "max": 100, "min": 1, "p50": 1, "p90": 3, "p95": 4, "p99": 13}`

## Checkpoint backfill

- Batches: 0
- Blocks: 0
- Outcomes: `{}`
- Batch sizes: `{"count": 0, "max": 0, "min": 0, "p50": 0, "p90": 0, "p95": 0, "p99": 0}`
- Total verification time: 0.000000 s

## BLS APIs

| API | Calls | Items | Size p50 | Size p95 | Size p99 | Duration p95 (us) |
|---|---:|---:|---:|---:|---:|---:|
| fast_aggregate_verify | 381 | 192938 | 510 | 510 | 511 | 1889.706 |
| single_verify | 567 | 567 | 1 | 1 | 1 | 1452.118 |
| verify_multiple_signatures | 95353 | 169020 | 1 | 4 | 14 | 2812.733 |

## Fallback

- Events: 0
- Checks: 0
- Invalid items: 0
