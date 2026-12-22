# Results: where each table and figure comes from

Every directory holds the measured data of one experiment: raw benchmark logs with their run conditions, and the
parsed tables the paper quotes. The scripts that produced them are under `code/harnesses/` (see its README).
Trace-based values (live node, mainnet traces, recovery, backfill) are in `../traces/` and are recomputed by
`../traces/check_paper_values.py`. Unless noted, data are from the reference host (Intel i3-1005G1).

| Paper | Files | Notes |
|---|---|---|
| Sec. 1, share of the slot; Sec. 6.5, Table 7 | `../traces/live-node/` | per-slot and per-batch data of the four one-hour windows |
| Sec. 2.2, batch sizes | `../traces/mainnet-batch-trace/`, `../traces/live-node/`, `../traces/recovery/` | Zen 5 sizes before deduplication and after aggregation, and FastAggregateVerify key counts (`mainnet-batch-trace/`); reference-host sizes (`live-node/`); pending-attestation calls of the five recovery episodes (`recovery/`). The six-hour run in `../traces/six-hour-all-subnets/` is additional data, not in the paper |
| Table 2, the cycle examples of Sec. 4.1, and App. C (Table 9, front-end schedules and Miller-loop grouping); the scalar-multiplication window sweep is additional data, not in the paper | `scalar-window-and-schedules/` | `parsed/sched.md` (Miller loop per pair, scalar multiplication per window); `frontend-i3/r1/parsed/frontend.md` (cycles per call of each front-end stage and width); `zen5-frontend/` (Zen 5); the selected schedules are `code/library/experiments/*-selection.json` and `miller-schedule.json` |
| Sec. 6.1, Table 3, left panel (production API); Sec. 6.1, single-signature and FastAggregateVerify latency | `prysm-boundary/parsed/tables.md` | sections "Main paths, turbo ON" and "Small VMS batches, turbo ON"; raw Go benchmark logs in `prysm-boundary/raw/` |
| Sec. 6.1, Table 3, column "3 workers", and the speedups with equal thread counts (Sec. 6.1, also in the abstract); Sec. 6.2, adapter factor with three workers | `ablation/report_tables.md` | section "Thread-budget sensitivity": column `X1/X3w3 total`, and `X1/X4w3 adapter` for the adapter factor. n = 2 is not part of the ablation: section "Worker-cap sweep", `K:blst` divided by `K:opt-w3` |
| Sec. 6.1, FAV worker counts | `prysm-boundary/parsed/tables.md` | sections "Single worker" and "FAV n=512 worker sensitivity" |
| Sec. 6.6, cost of a failed batch | `prysm-boundary/parsed/tables.md` | section "Invalid-batch failure path" (n = 780) |
| Sec. 6.2, Table 4; App. B, single-signature verification | `prysm-boundary/parsed/tables.md` | section "C-level API"; `liu` is the cited single-instance-oriented library |
| Sec. 6.7, clock frequency | `frequency/`, `prysm-boundary/parsed/tables.md` | `summary.txt`: effective clock while each backend runs VMS n = 1000; turbo-off tables in `tables.md` |
| Sec. 6.1, Table 3, right panel (ablation), discussed in Sec. 6.2 | `ablation/report_tables.md` | sections "Ablation arms" and "Decomposition"; second view: "Width-one regimes" |
| Sec. 6.2, Table 5 | `ablation/report_tables.md` | sections "Breakdown summary, opt" and "Breakdown summary, Prysm/blst"; per-run stage timers in `ablation/stages.md` and `ablation/raw/stages/` |
| Sec. 6.3, Table 6 (Prysm rows) | `zen5-prysm/` | Zen 5 host, boost off; Go benchmark logs, five repetitions per size: `small-t{32,8,4}-*.log`, `mainpaths-t32-*.log` |
| Sec. 6.3, start-up calibration | `calibration/i3/`, `calibration/zen5/` | `parsed/exp3.md`: exhaustive plan sweep, calibration decisions, start-up cost, end-to-end latency (repetitions pooled by `code/harnesses/calibration/parse_exp3.py`); the count of decisions that increased latency is printed by `harm_exp3.py` in the same directory. The reference-host sweep (`i3/raw/sweep-opt.log`) was run with an earlier build of the calibration code, on the same native library archive, than the calibration and end-to-end runs |
| Sec. 6.5, Table 7 (replay) and the text on block replay | `block-import-replay/cpu-summary.md`, `block-import-replay/analysis/summary.md` | 128 mainnet blocks, ten repetitions per backend; import time, process CPU and completion time in `cpu-summary.md`; state-transition and signature-verification times in `analysis/summary.md`. The split of the difference in import time into verification calls and public-key aggregation is from separate runs: `block-import-replay/decomposition/` (`decomp/decomp.md`; see its README) |
| Sec. 6.5, checkpoint backfill | `../traces/backfill/` | Zen 5 host |
| Sec. 6.6, flush interval and queue delay; Sec. 6.5, Table 7 queue waits | `gossip-load/flush-interval/flush-table.md`, `gossip-load/queue-delay/` | queue delay = arrival of a valid item until its batch starts verification (`code/harnesses/queue-delay/queue_delay.py`); live batches per second follow from the `batches` column of `queue-delay/live_queue.csv` over the one-hour windows |
| Sec. 6.6, Table 8 and the text on invalid signatures, including 12,000 requests/s | `gossip-load/pollution/run1/`, `run2/` | `summary.md` per run; each interval of Table 8 spans the two runs, for all seven rows (clean; 0.1%, 1% and 10% invalid, random and clustered); per-cell batch data in `cells/` |
| Sec. 6.6, limits of the improvement (bisection of failed batches, at 12,000 and 2,400 requests/s) | `gossip-load/bisection/` (see its README) | `analysis/summary.csv` per pass and variant, column `lat_valid_p99_ms`; `pivot.txt` side by side |
| Sec. 6.6, peer scoring | `gossip-load/peer-scoring/` | polluting peer rejected at its first invalid message; gossipsub publisher and flood publisher |
| Sec. 6.5, recovery | `recovery-download-variance/runs.tsv` | two recoveries of the same `blst` node from one snapshot to one target slot (188 and 1,763 s) |
| Sec. 6.4, Table 6 (client rows) and the speedup ranges over batch sizes | `other-clients/lighthouse/`, `other-clients/grandine/` | `python3 ../code/harnesses/clients-bench/summarize_clients.py other-clients` prints the medians and speedups: 1 signer per set at 1-512 sets, 16 signers per set at 8, 32 and 128 sets |
| Sec. 6.4, client tests | `other-clients/test-logs/` | Lighthouse: `lighthouse/` (BLS tests, 15 client-operation tests in `39-*`, differential cases in `47-*`). Grandine: `build/65-*` (710 state-transition cases), `build/68-*` and `69-*` (309 specification and 27 extra fork-choice tests), `build/71-*` (batch calls compared with `blst`) |
| Sec. 5, verdict equivalence, failure isolation, fuzzing and sanitizers | `validation/` (see `validation/README.md`) | `results/campaign-*`: differential and lifecycle cases (range sizes, partitions, widths, failure positions, late rejections); `results/fuzz/` and `logs/15-*`, `16-*`: fuzzing; `library-tests/`: native tests and sanitizers. Test sources: `code/library/integration/prysm/crypto/bls/blst/backend4_*_test.go` |
| Sec. 5, timing tests | `timing/` | `static-audit/`: branch and index audit of the release archive; `dudect/`: fixed-vs-random coefficients per kernel and the variable-time control; `zero-digit-class/`: zero-dominated coefficient class |
| Sec. 6.4, drand | `drand/results/tables.md` | 4,096 beacons of the drand classic chain (`drand/data/`) |
| additional data, not in the paper | `hardware-reach/` | release-asset download snapshot (2026-11-10) |
| Sec. 2, Table 1 | `client-survey/SIX-CLIENTS.md` | source locations of each client's batch-verification path |

Pollution runs: the matrix was run twice (`run1/`, `run2/`); at 2,400 requests/s with 1% randomly placed invalid
signatures, the 99th-percentile delay of valid items is 9.4 and 11.6 s with `blst` and 13.1 and 12.9 ms with AVXPoS.

The shares of the slot with overlapping BLS calls counted once (Sec. 6.5) need per-call times, which are not released
(see `../traces/README.md`); no file here contains them.

Client runs (Sec. 6.4): the first line of every file in `other-clients/conditions/` carries a fixed label of the runner
script that names library commit `36d61b9` and archive `3b24c15a`. The label was not updated when the library changed.
The reported runs are the last block of each file (2026-11-16, AVXPoS binaries `8119a5df` for Lighthouse and `3cbadb9a`
for Grandine), built after the client archive had been regenerated from library archive `83e1e0fe`
(`other-clients/test-logs/build/01-make_opt_subset-zd2.log`, `other-clients/test-logs/lighthouse/02-archives.txt` and
`37-binaries.txt`). Earlier blocks in the same files, and the files dated before 2026-11-16 in
`other-clients/test-logs/build/` (`01-make_opt_subset.log`, `02-environment.txt`, `10-13`, `30-39`, `46`, `47`, `49`),
belong to earlier builds and are kept as a record.
