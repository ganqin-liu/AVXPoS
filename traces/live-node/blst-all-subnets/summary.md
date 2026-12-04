# Prysm BLS Trace Summary

- Events: 365733
- Malformed lines: 0
- Dropped events: 0
- Backends: `{"blst": 365733}`

## Per-slot BLS API time

- Slots: 311
- Duration p50: 1180.356 ms (9.836% of a slot)
- Duration p95: 3330.984 ms (27.758% of a slot)
- Duration p99: 6316.359 ms (52.636% of a slot)

## Gossip batches

- Batches: 120979
- Flush reasons: `{"limit": 3560, "timer": 117419}`
- Outcomes: `{"valid": 120979}`
- Before dedup: `{"count": 120979, "max": 1220, "min": 1, "p50": 5, "p90": 95, "p95": 325, "p99": 1000}`
- After aggregation: `{"count": 120979, "max": 264, "min": 1, "p50": 1, "p90": 2, "p95": 4, "p99": 10}`

## Checkpoint backfill

- Batches: 0
- Blocks: 0
- Outcomes: `{}`
- Batch sizes: `{"count": 0, "max": 0, "min": 0, "p50": 0, "p90": 0, "p95": 0, "p99": 0}`
- Total verification time: 0.000000 s

## BLS APIs

| API | Calls | Items | Size p50 | Size p95 | Size p99 | Duration p95 (us) |
|---|---:|---:|---:|---:|---:|---:|
| fast_aggregate_verify | 532 | 269559 | 510 | 510 | 510 | 2963.751 |
| single_verify | 602 | 602 | 1 | 1 | 1 | 1715.609 |
| verify_multiple_signatures | 121685 | 523434 | 1 | 4 | 11 | 4145.531 |

## Fallback

- Events: 0
- Checks: 0
- Invalid items: 0
