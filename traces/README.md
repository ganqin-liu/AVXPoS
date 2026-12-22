# Minimized mainnet-trace release

The paper's trace-based values come from 14 raw JSONL trace files (2.54 GB) written by the opt-in BLS tracer
(`code/library/integration/prysm/crypto/bls/trace/trace.go`). The raw files are withheld; this directory keeps the
quantities the paper reports, in per-slot, per-batch, or per-episode form, plus the SHA-256 of each withheld file
(`manifests/raw_sha256.txt`).

```
python3 check_paper_values.py      # recomputes 114 values from this directory and compares them with the reported ones
```

The script labels each value with the section or table of the paper that prints it. Some of the 114 values are
labelled `not printed`: they belong to additional released data (for example the six-hour run and per-episode
recovery details).

## What a raw event contains (the withheld data)

One JSON object per BLS call or batch: `schema`, `time_unix_ns` (end of the call), `kind` (`bls_api`,
`signature_batch`, `fallback`, `gossip_batch`, `gossip_fallback`, `backfill_batch`, `pending_attestation_batch`,
`recovery_block_delay`, `tracer_stats`), `api`, `backend` (`blst` or `opt`), `source`, `flush_reason`, `outcome`,
`error_class` (a class, never an error string), counts (`requests`, `items`, `public_keys`, `unique_messages`,
`before_dedup`, `after_dedup`, `after_aggregation`, `duplicates_removed`, `fallback_checks`, `invalid_items`), latencies
(`duration_ns`, `aggregation_ns`, `verification_ns`), per-batch queue waits (`queue_wait_p50_ns`, `queue_wait_p95_ns`,
`queue_wait_max_ns`; the live-node AVXPoS windows also record `queue_wait_p99_ns` and `queue_wait_sum_ns`, added by
`code/harnesses/load/patches/0003-trace-queue-wait-fields.patch`), `description_counts` (counts per fixed category such
as `attestation` or `sync_committee`), and `dropped_events`. There is no field for signatures, public keys, messages,
roots, peer identities, validator indices, or addresses. The only identifying-in-principle content of a raw file is
its nanosecond timeline of one node's verification activity, which this release replaces with the data below.

## Per-slot BLS time (`live-node/*/slot_timeseries.csv`)

Columns: `slot`, `slot_start_unix`, `calls`, `items`, `duration_ns`, `union_ns`. A BLS call (`bls_api` event) is
assigned to the slot in which it ends. `duration_ns` is the sum of the durations of the calls of a slot, so
concurrent calls count separately. `union_ns` is the length of the union of the [start, end] intervals of the same
calls, so overlapping time counts once; the intervals are not clipped to the slot, and a call that started in the
previous slot contributes its whole duration to the slot in which it ends. The shares in Sec. 6.5 are nearest-rank
quantiles over the slots, divided by 12 s. `union_ns` was computed from the withheld raw files; the other columns
are the output of the analyzer.

## Layout

| Directory | Paper | Contents |
|---|---|---|
| `live-node/{blst,avxpos}-{default,all-subnets}/` | Sec. 1 (share of the slot), Sec. 6.5 (Table 7) | one-hour windows on the reference host: analyzer output (`summary.json`, `slot_timeseries.csv` with one row per slot, `batch_size_cdf.csv`) and `gossip_batches.csv`, one row per gossip batch (size, flush reason, median and maximum queue wait of its messages), sorted so that no timeline survives. `blst` windows: 2026-11-08; AVXPoS windows: 2026-11-16 |
| `mainnet-batch-trace/blst-all-subnets/` | Sec. 2.2 (batch sizes) | one-hour all-subnets trace, `blst`, Zen 5 host, 2026-07-30: analyzer output |
| `six-hour-all-subnets/blst/` | additional data, not in the paper | six-hour all-subnets run, `blst`, Zen 5 host: analyzer output (pending-attestation batches, VMS size thresholds) |
| `recovery/` | Sec. 2.2 (recovery episodes) | five controlled four-slot block delays, AVXPoS, Zen 5 host: `episodes.tsv`, per-run VMS sizes and last-call times (`analysis/summary.json`) |
| `backfill/{blst,avxpos}/` | Sec. 6.5 (checkpoint backfill) | 100 checkpoint-backfill batches per backend at the 128-block cap, Zen 5 host: `batches.csv` (one row per verified batch; time relative to the first batch), `timeline.tsv` (head ready, first and last batch), analyzer output |
| `manifests/raw_sha256.txt` | | SHA-256 of every withheld raw file |

The analyzers that produced the `summary.json` files are `code/tracer-tools/analyze_bls_trace.py` and
`analyze_pending_recovery.py` (unmodified); each `gossip_batches.csv` keeps five fields of the raw `gossip_batch`
events and sorts the rows. New traces can be collected on any node with
`PRYSM_BLS_TRACE_FILE` (see `code/tracer-tools/README.md`).
