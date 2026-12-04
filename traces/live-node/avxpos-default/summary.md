# Prysm BLS Trace Summary

- Events: 225289
- Malformed lines: 0
- Dropped events: 0
- Backends: `{"opt": 225289}`

## Per-slot BLS API time

- Slots: 307
- Duration p50: 234.816 ms (1.957% of a slot)
- Duration p95: 339.708 ms (2.831% of a slot)
- Duration p99: 370.620 ms (3.089% of a slot)

## Gossip batches

- Batches: 74409
- Flush reasons: `{"timer": 74409}`
- Outcomes: `{"valid": 74409}`
- Before dedup: `{"count": 74409, "max": 207, "min": 1, "p50": 2, "p90": 10, "p95": 19, "p99": 42}`
- After aggregation: `{"count": 74409, "max": 53, "min": 1, "p50": 1, "p90": 3, "p95": 5, "p99": 12}`

## Checkpoint backfill

- Batches: 0
- Blocks: 0
- Outcomes: `{}`
- Batch sizes: `{"count": 0, "max": 0, "min": 0, "p50": 0, "p90": 0, "p95": 0, "p99": 0}`
- Total verification time: 0.000000 s

## BLS APIs

| API | Calls | Items | Size p50 | Size p95 | Size p99 | Duration p95 (us) |
|---|---:|---:|---:|---:|---:|---:|
| fast_aggregate_verify | 306 | 154490 | 510 | 510 | 511 | 989.554 |
| single_verify | 639 | 639 | 1 | 1 | 1 | 792.951 |
| verify_multiple_signatures | 74884 | 129498 | 1 | 6 | 12 | 1530.111 |

## Fallback

- Events: 0
- Checks: 0
- Invalid items: 0
