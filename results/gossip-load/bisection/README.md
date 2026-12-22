# Gossip load: bisection of failed batches

Comparison of Prysm's default handling of a failed gossip batch with a Teku-style bisection of the batch, under
the same streams as `../pollution/`. Harness: `code/harnesses/load/`. Reference host (`i3-host`), `GOMAXPROCS=4`.

## Variants

| Directory | `PRYSM_BLS_BISECT_MIN` | A batch that fails verification |
|---|---|---|
| `base` | 0 (off; same as unset) | Prysm's default: every request of the batch is verified on its own |
| `b25` | 25 | bisected while the failed part has at least 25 requests |
| `b2` | 2 | full bisection |

The code is `code/harnesses/load/patches/0004-gossip-bisect.patch` (on `beacon-chain/sync/batch_verifier.go`). It is an
experiment switch and is not part of the released backend. With threshold k:

- A failed batch (verification or aggregation) of at least k requests is split at `len/2` into two halves. Each half is
  joined, deduplicated, aggregated and verified as one batch, like the original batch.
- The requests of a half that verifies are accepted at once, without individual checks.
- A half that fails and has at least k requests is split again in the same way. A failed part with fewer than k
  requests gets the error, and each of its callers then runs Prysm's individual verification in its own goroutine.
  A batch that fails with fewer than k requests goes to that fallback directly.
- The halves are verified one after the other (first half first, depth first) in the verifier routine, so no new batch
  is started until the bisection of the failed one ends.
- With tracing on, each verified part emits a `gossip_bisect` event (backend, source, outcome, number of requests,
  duration). Individual checks emit `gossip_fallback`, as in the default.

## Build

The patch applies after the two patches that `code/harnesses/load/src/build_harness.sh` applies. It is not in that
script's list. From `code/library/integration/prysm`, before the test binaries are built:

    for p in 0002-flush-interval-env 0003-trace-queue-wait-fields 0004-gossip-bisect; do
      patch -p1 < ../../../harnesses/load/patches/$p.patch
    done

All six arms (three variants times two backends), including `base`, used one binary built with 0004
(`conditions/driver.log` has its SHA-256 and that of the native library archive). The earlier runs in `../pollution/`
were built without 0004.

## Passes

| Directory | Offered load | Runs | Arm order |
|---|---|---|---|
| `r1` | 2,400 requests/s | first | base, b25, b2; for each, `blst` then `opt` (AVXPoS) |
| `r2` | 2,400 requests/s | second | r1 reversed |
| `hi` | 12,000 requests/s | single run | as r1 |

Each arm has seven cells of 20 s: no invalid signatures, and 0.1%, 1% and 10% invalid, placed randomly or in clusters.
Arrivals are Poisson and the flush interval is 5 ms. `conditions/driver-pollution.sh` is the part of the driver script
that ran the matrix.

## Files

- `<pass>/<variant>/analysis/`: output of `code/harnesses/load/src/analyze_pollution.py` (`summary.csv`, `summary.md`,
  per-cell batch data in `cells/`).
- `<pass>/<variant>/{blst,opt}/`: `manifest.tsv`, and `meta.json` and `test.log` of each cell. The per-item, queue and
  trace files (3.4 GB) are not included.
- `bisect_events.csv`: number of `gossip_bisect` events in the raw trace of each cell. It is zero in every `base` cell.
  In `b25` and `b2` it is nonzero in some cells and zero in others, among them every cell without invalid signatures.
- `pivot.txt`: the three passes side by side, printed by
  `python3 code/harnesses/load/src/bisection_pivot.py results/gossip-load/bisection`. Each variant-backend column of
  its header takes two cells, r1 / r2 and then hi.
- `conditions/`: excerpt of the driver log, host snapshots before and after the matrix, and the log of each step.

The analyzer predates the bisection and does not read `gossip_bisect` events. In `b25` and `b2`, the columns derived
from batch and fallback durations (`verifier_busy_frac`, `batch_cpu_ms_per_s`, the batch duration columns,
`diag_cpu_*`, `fallback_cpu_ms_per_s`) do not include the time spent verifying halves. The latency columns (`lat_*`)
are measured per item and include it.

## Numbers in the paper

Sec. 6.6, limits of the improvement:

> With Prysm's fallback, a failed batch requires O(n) individual checks. In one run with 0.1% [12,000 requests/s,
> random], a Teku-style bisection of failed batches of at least 25 requests, added to Prysm for comparison (halves verified in turn),
> lowered the 99th percentile to 107 ms with AVXPoS, while blst still fell behind (10.9 s). At 2,400 requests per second with random
> invalid signatures, bisection left blst at 2.0–2.4 s for 1% and raised the 99th percentile of AVXPoS to about 7 s for
> 10%.

All values are the column `lat_valid_p99_ms` (99th percentile of the delay of valid items) of
`<pass>/<variant>/analysis/summary.csv`, in the row with the given `backend` and `cell`.

| Paper | File | `backend`, `cell` | Value (ms) |
|---|---|---|---|
| 107 ms: AVXPoS with bisection, 12,000 requests/s, 0.1% random | `hi/b25/analysis/summary.csv` | `opt`, `r0.001_random_rate12000` | 107.3 |
| "lowered" from: AVXPoS without bisection, same load | `hi/base/analysis/summary.csv` | `opt`, `r0.001_random_rate12000` | 31,973 |
| 10.9 s: `blst` with bisection, same load | `hi/b25/analysis/summary.csv` | `blst`, `r0.001_random_rate12000` | 10,873 |
| 2.0–2.4 s: `blst` with bisection, 2,400 requests/s, 1% random | `r1/b25/...`, `r2/b25/...` | `blst`, `r0.01_random_rate2400` | 2,004 and 2,407 |
| about 7 s: AVXPoS with bisection, 2,400 requests/s, 10% random | `r1/b25/...`, `r2/b25/...` | `opt`, `r0.1_random_rate2400` | 6,651 and 6,933 |
| compared with AVXPoS without bisection, same load | `r1/base/...`, `r2/base/...` | `opt`, `r0.1_random_rate2400` | 111.4 and 46.97 (see "Foreign processes" for r1) |

For the same cell without bisection, Table 8 of the paper gives 51.40–54.27 ms, from the earlier runs in
`../pollution/`. `blst` without bisection at 12,000 requests/s with 0.1% random invalid signatures, not quoted in this
text, is at least 62,781 ms (`hi/base/analysis/summary.csv`; lower bound, queue not drained).

## Checks and limits

**Verdicts.** All 126 cells have `invalid_accepted` = 0 and `valid_rejected` = 0 in `summary.csv`, and no `test.log`
contains a `CORRECTNESS` failure. `bisection_pivot.py` checks these two counts, `test_pass` and the backend name
reported by the binary. The counts cover the items that had received a verdict when the harness stopped waiting.

**Queue not drained.** The harness waits at most 60 s after the last request is sent. In the 19 cells below, items were
still in flight then: `items_unassigned` > 0, `drain_ms_after_send_end` is about 60,000, and `test.log` ends in FAIL
with a timeout (`test_pass` = True in `meta.json` and `summary.csv` refers to the verdicts only). Their latencies cover
completed items only and are reported as lower bounds. The omitted items had waited at least 60 s.

| Pass, variant, backend | Cells (invalid ratio and placement) |
|---|---|
| r1 `b2` `blst` | 10% random |
| r2 `b2` `blst` | 10% random |
| hi `base` `blst` | 0.1% random; 1% random and clustered; 10% random and clustered |
| hi `base` `opt` | 1% random; 10% random and clustered |
| hi `b25` `blst` | 1% random; 10% random and clustered |
| hi `b25` `opt` | 10% random |
| hi `b2` `blst` | 1% random; 10% random and clustered |
| hi `b2` `opt` | 10% random and clustered |

**Foreign processes.** When r1 `base` `opt` started, the driver logged `make` and `cc1` processes that were not part of
the experiment. Its 99th percentile with 10% random invalid signatures (111 ms) is more than twice that of r2 (47 ms).

**Single run.** `hi` was run once.
