# Results: where each table and figure comes from

Every directory holds the measured data of one experiment: raw benchmark logs with their run conditions, and the
parsed tables the paper quotes. The scripts that produced them are under `code/harnesses/` (see its README).
Trace-based values (live node, mainnet traces, recovery, backfill) are in `../traces/` and are recomputed by
`../traces/check_paper_values.py`. Unless noted, data are from the reference host (Intel i3-1005G1).

| Paper | Files | Notes |
|---|---|---|
| Sec. 1, share of the slot; Sec. 6.5, Table 7 | `../traces/live-node/` | per-slot and per-batch data of the four one-hour windows |
| Sec. 2.2, batch sizes; the six-hour run is additional data, not in the paper | `../traces/mainnet-batch-trace/`, `../traces/six-hour-all-subnets/` | Zen 5 host, `blst` |
| Table 2 and App. C (Table 9, front-end schedules and Miller-loop grouping); the scalar-multiplication window sweep is additional data, not in the paper | `scalar-window-and-schedules/` | `parsed/sched.md` (Miller loop per pair, scalar multiplication per window); `frontend-i3/r1/parsed/frontend.md` (cycles per call of each front-end stage and width); `zen5-frontend/` (Zen 5); the selected schedules are `code/library/experiments/*-selection.json` and `miller-schedule.json` |
| Sec. 6.1, Table 3 (production API) | `prysm-boundary/parsed/tables.md` | sections "Main paths, turbo ON" and "Small VMS batches, turbo ON"; raw Go benchmark logs in `prysm-boundary/raw/` |
| Sec. 6.1, FAV worker counts | `prysm-boundary/parsed/tables.md` | sections "Single worker" and "FAV n=512 worker sensitivity" |
| Sec. 6.6, cost of a failed batch | `prysm-boundary/parsed/tables.md` | section "Invalid-batch failure path" (n = 780) |
| Sec. 6.2, Table 4; App. B, single-signature verification | `prysm-boundary/parsed/tables.md` | section "C-level API"; `liu` is the cited single-instance-oriented library |
| Sec. 6.7, clock frequency | `frequency/`, `prysm-boundary/parsed/tables.md` | `summary.txt`: effective clock while each backend runs VMS n = 1000; turbo-off tables in `tables.md` |
| Sec. 6.2, Table 3 (ablation) | `ablation/report_tables.md` | sections "Ablation arms" and "Decomposition"; second view: "Width-one regimes" |
| Sec. 6.2, Table 5 | `ablation/report_tables.md` | sections "Breakdown summary, opt" and "Breakdown summary, Prysm/blst"; per-run stage timers in `ablation/stages.md` and `ablation/raw/stages/` |
| Sec. 6.3, Table 6 (Prysm rows) | `zen5-prysm/` | Zen 5 host, boost off; Go benchmark logs, five repetitions per size: `small-t{32,8,4}-*.log`, `mainpaths-t32-*.log` |
| Sec. 6.3, start-up calibration | `calibration/i3/`, `calibration/zen5/` | `parsed/exp3.md`: exhaustive plan sweep, calibration decisions, start-up cost |
| Sec. 6.5, Table 7 (replay) | `block-import-replay/cpu-summary.md` | 128 mainnet blocks, ten repetitions per backend; per-block stage times in `analysis/` |
| Sec. 6.5, checkpoint backfill | `../traces/backfill/` | Zen 5 host |
| Sec. 6.6, flush interval and queue delay | `gossip-load/flush-interval/flush-table.md`, `gossip-load/queue-delay/` | queue delay = arrival of a valid item until its batch starts verification (`code/harnesses/queue-delay/queue_delay.py`) |
| Sec. 6.6, Table 8 | `gossip-load/pollution/run1/`, `run2/` | `summary.md` per run; two runs per cell; per-cell batch data in `cells/` |
| Sec. 6.6, peer scoring | `gossip-load/peer-scoring/` | polluting peer rejected at its first invalid message; gossipsub publisher and flood publisher |
| Sec. 6.5, recovery | `recovery-download-variance/runs.tsv` | two recoveries of the same `blst` node from one snapshot to one target slot (188 and 1,763 s) |
| Sec. 6.4, Table 6 (client rows) | `other-clients/lighthouse/`, `other-clients/grandine/` | `python3 ../code/harnesses/clients-bench/summarize_clients.py other-clients` prints the medians and speedups; test logs in `other-clients/test-logs/` |
| Sec. 5, verdict equivalence and failure isolation | `validation/` | `results/campaign-*`: differential and lifecycle cases (range sizes, partitions, widths, failure positions, late rejections); `results/fuzz/`; `library-tests/`: native tests and sanitizers |
| Sec. 5, timing tests | `timing/` | `static-audit/`: branch and index audit of the release archive; `dudect/`: fixed-vs-random coefficients per kernel and the variable-time control; `zero-digit-class/`: zero-dominated coefficient class |
| Sec. 6.4, drand | `drand/results/tables.md` | 4,096 beacons of the drand classic chain (`drand/data/`) |
| additional data, not in the paper | `hardware-reach/` | release-asset download snapshot (2026-11-10) |
| Sec. 2, Table 1 | `client-survey/SIX-CLIENTS.md` | source locations of each client's batch-verification path |

Pollution runs: the matrix was run twice (`run1/`, `run2/`); at 2,400 requests/s with 1% randomly placed invalid
signatures, the 99th-percentile delay of valid items is 9.4 and 11.6 s with `blst` and 13.1 and 12.9 ms with AVXPoS.
