# Prysm BLS Trace Summary

- Events: 843436
- Malformed lines: 0
- Dropped events: 0
- Backends: `{"blst": 843436}`

## Per-slot BLS API time

- Slots: 306
- Duration p50: 905.054 ms (7.542% of a slot)
- Duration p95: 1176.687 ms (9.806% of a slot)
- Duration p99: 1374.937 ms (11.458% of a slot)

## Gossip batches

- Batches: 280400
- Flush reasons: `{"limit": 4, "timer": 280396}`
- Outcomes: `{"valid": 280400}`
- Before dedup: `{"count": 280400, "max": 1000, "min": 1, "p50": 12, "p90": 62, "p95": 85, "p99": 162}`
- After aggregation: `{"count": 280400, "max": 83, "min": 1, "p50": 1, "p90": 2, "p95": 3, "p99": 7}`

## Checkpoint backfill

- Batches: 0
- Blocks: 0
- Outcomes: `{}`
- Batch sizes: `{"count": 0, "max": 0, "min": 0, "p50": 0, "p90": 0, "p95": 0, "p99": 0}`
- Total verification time: 0.000000 s

## BLS APIs

| API | Calls | Items | Size p50 | Size p95 | Size p99 | Duration p95 (us) |
|---|---:|---:|---:|---:|---:|---:|
| fast_aggregate_verify | 480 | 243959 | 510 | 510 | 510 | 1118.945 |
| single_verify | 556 | 556 | 1 | 1 | 1 | 726.901 |
| verify_multiple_signatures | 281005 | 534000 | 1 | 3 | 7 | 1181.715 |

## Fallback

- Events: 0
- Checks: 0
- Invalid items: 0
