# Prysm BLS Trace Summary

- Events: 4581452
- Malformed lines: 0
- Dropped events: 0
- Backends: `{"blst": 4581452}`

## Per-slot BLS API time

- Slots: 1807
- Duration p50: 794.855 ms (6.624% of a slot)
- Duration p95: 994.335 ms (8.286% of a slot)
- Duration p99: 1181.415 ms (9.845% of a slot)

## Gossip batches

- Batches: 1522620
- Flush reasons: `{"limit": 15, "timer": 1522605}`
- Outcomes: `{"valid": 1522620}`
- Before dedup: `{"count": 1522620, "max": 1000, "min": 1, "p50": 19, "p90": 81, "p95": 108, "p99": 190}`
- After aggregation: `{"count": 1522620, "max": 68, "min": 1, "p50": 1, "p90": 2, "p95": 2, "p99": 5}`

## Checkpoint backfill

- Batches: 0
- Blocks: 0
- Outcomes: `{}`
- Batch sizes: `{"count": 0, "max": 0, "min": 0, "p50": 0, "p90": 0, "p95": 0, "p99": 0}`
- Total verification time: 0.000000 s

## BLS APIs

| API | Calls | Items | Size p50 | Size p95 | Size p99 | Duration p95 (us) |
|---|---:|---:|---:|---:|---:|---:|
| fast_aggregate_verify | 2044 | 1037315 | 511 | 511 | 512 | 1023.858 |
| single_verify | 3640 | 3640 | 1 | 1 | 1 | 723.569 |
| verify_multiple_signatures | 1525920 | 2487226 | 1 | 2 | 6 | 1059.709 |

## Fallback

- Events: 0
- Checks: 0
- Invalid items: 0
