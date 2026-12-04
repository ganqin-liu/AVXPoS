# Prysm BLS Trace Summary

- Events: 329776
- Malformed lines: 0
- Dropped events: 0
- Backends: `{"opt": 329776}`

## Per-slot BLS API time

- Slots: 843
- Duration p50: 61.455 ms (0.512% of a slot)
- Duration p95: 142.166 ms (1.185% of a slot)
- Duration p99: 177.022 ms (1.475% of a slot)

## Gossip batches

- Batches: 93001
- Flush reasons: `{"timer": 93001}`
- Outcomes: `{"valid": 93001}`
- Before dedup: `{"count": 93001, "max": 350, "min": 1, "p50": 2, "p90": 9, "p95": 15, "p99": 39}`
- After aggregation: `{"count": 93001, "max": 78, "min": 1, "p50": 1, "p90": 3, "p95": 5, "p99": 11}`

## Checkpoint backfill

- Batches: 100
- Blocks: 12762
- Outcomes: `{"valid": 100}`
- Batch sizes: `{"count": 100, "max": 128, "min": 126, "p50": 128, "p90": 128, "p95": 128, "p99": 128}`
- Total verification time: 0.233481 s

## BLS APIs

| API | Calls | Items | Size p50 | Size p95 | Size p99 | Duration p95 (us) |
|---|---:|---:|---:|---:|---:|---:|
| fast_aggregate_verify | 38564 | 19522177 | 509 | 512 | 512 | 488.614 |
| single_verify | 8896 | 8896 | 1 | 1 | 1 | 352.831 |
| verify_multiple_signatures | 94808 | 352823 | 1 | 6 | 18 | 587.312 |

## Fallback

- Events: 0
- Checks: 0
- Invalid items: 0
