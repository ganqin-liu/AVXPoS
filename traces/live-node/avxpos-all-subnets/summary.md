# Prysm BLS Trace Summary

- Events: 600183
- Malformed lines: 0
- Dropped events: 0
- Backends: `{"opt": 600183}`

## Per-slot BLS API time

- Slots: 305
- Duration p50: 765.125 ms (6.376% of a slot)
- Duration p95: 1250.339 ms (10.419% of a slot)
- Duration p99: 2301.520 ms (19.179% of a slot)

## Gossip batches

- Batches: 199221
- Flush reasons: `{"limit": 32, "timer": 199189}`
- Outcomes: `{"valid": 199221}`
- Before dedup: `{"count": 199221, "max": 1006, "min": 1, "p50": 18, "p90": 95, "p95": 131, "p99": 237}`
- After aggregation: `{"count": 199221, "max": 71, "min": 1, "p50": 1, "p90": 2, "p95": 2, "p99": 5}`

## Checkpoint backfill

- Batches: 0
- Blocks: 0
- Outcomes: `{}`
- Batch sizes: `{"count": 0, "max": 0, "min": 0, "p50": 0, "p90": 0, "p95": 0, "p99": 0}`
- Total verification time: 0.000000 s

## BLS APIs

| API | Calls | Items | Size p50 | Size p95 | Size p99 | Duration p95 (us) |
|---|---:|---:|---:|---:|---:|---:|
| fast_aggregate_verify | 481 | 243292 | 509 | 510 | 511 | 1096.580 |
| single_verify | 561 | 561 | 1 | 1 | 1 | 823.157 |
| verify_multiple_signatures | 199832 | 465131 | 1 | 2 | 5 | 1871.798 |

## Fallback

- Events: 0
- Checks: 0
- Invalid items: 0
