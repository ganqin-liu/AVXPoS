# Prysm BLS Trace Summary

- Events: 425909
- Malformed lines: 0
- Dropped events: 0
- Backends: `{"blst": 425909}`

## Per-slot BLS API time

- Slots: 592
- Duration p50: 213.235 ms (1.777% of a slot)
- Duration p95: 283.135 ms (2.359% of a slot)
- Duration p99: 371.613 ms (3.097% of a slot)

## Gossip batches

- Batches: 140486
- Flush reasons: `{"timer": 140486}`
- Outcomes: `{"valid": 140486}`
- Before dedup: `{"count": 140486, "max": 507, "min": 1, "p50": 2, "p90": 10, "p95": 18, "p99": 44}`
- After aggregation: `{"count": 140486, "max": 55, "min": 1, "p50": 1, "p90": 4, "p95": 6, "p99": 11}`

## Checkpoint backfill

- Batches: 101
- Blocks: 12890
- Outcomes: `{"valid": 101}`
- Batch sizes: `{"count": 101, "max": 128, "min": 126, "p50": 128, "p90": 128, "p95": 128, "p99": 128}`
- Total verification time: 0.439103 s

## BLS APIs

| API | Calls | Items | Size p50 | Size p95 | Size p99 | Duration p95 (us) |
|---|---:|---:|---:|---:|---:|---:|
| fast_aggregate_verify | 684 | 346870 | 510 | 512 | 512 | 1063.352 |
| single_verify | 1178 | 1178 | 1 | 1 | 1 | 629.928 |
| verify_multiple_signatures | 141641 | 280266 | 1 | 6 | 12 | 1050.733 |

## Fallback

- Events: 0
- Checks: 0
- Invalid items: 0
