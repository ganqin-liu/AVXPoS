# Results: where each table and figure comes from

Every directory holds the measured data of one experiment: raw benchmark logs with their run conditions, and the
parsed tables the paper quotes. The scripts that produced them are under `code/harnesses/` (see its README).
Trace-based values (live node, mainnet traces, recovery, backfill) are in `../traces/` and are recomputed by
`../traces/check_paper_values.py`. Unless noted, data are from the reference host (Intel i3-1005G1).

| Paper | Files | Notes |
|---|---|---|
| Sec. 2, share of the slot; Sec. 7, `tab:live-node`, live queue wait | `../traces/live-node/` | per-slot and per-batch data of the four one-hour windows |
| Sec. 2, batch shape; App., `tab:mainnet-batch-trace` and the six-hour run | `../traces/mainnet-batch-trace/`, `../traces/six-hour-all-subnets/` | Zen 5 host, `blst` |
| `tab:stage-widths`, App. front-end schedules (`tab:stage-costs`, `tab:optimization_strategy`), App. Miller-loop grouping (`fig:miller-loop-paths`), App. scalar-multiplication windows (`fig:scalar-window-selection`) | `scalar-window-and-schedules/` | `parsed/sched.md` (Miller loop per pair, scalar multiplication per window); `frontend-i3/r1/parsed/frontend.md` (cycles per call of each front-end stage and width); `zen5-frontend/` (Zen 5); the selected schedules are `code/library/experiments/*-selection.json` and `miller-schedule.json` |
| Sec. 7, `tab:eth-pos-path`, `fig:mav-gap` | `prysm-boundary/parsed/tables.md` | sections "Main paths, turbo ON" and "Small VMS batches, turbo ON"; raw Go benchmark logs in `prysm-boundary/raw/` |
| App. single-worker and worker-sensitivity figures | `prysm-boundary/parsed/tables.md` | sections "Single worker" and "FAV n=512 worker sensitivity" |
| App. invalid-batch failure cost (`tab:invalid-batch-failure`) | `prysm-boundary/parsed/tables.md` | section "Invalid-batch failure path" (n = 780) |
| App. C-level API (`tab:speedup_results`) | `prysm-boundary/parsed/tables.md` | section "C-level API"; `liu` is the cited single-instance-oriented library |
| App. frequency behavior (`tab:intel-turbo`) | `frequency/`, `prysm-boundary/parsed/tables.md` | `summary.txt`: effective clock while each backend runs VMS n = 1000; turbo-off tables in `tables.md` |
| Sec. 7, `tab:ablation` | `ablation/report_tables.md` | sections "Ablation arms" and "Decomposition"; second view: "Width-one regimes" |
| App. latency by stage (`tab:stage-latency`) | `ablation/report_tables.md` | sections "Breakdown summary, opt" and "Breakdown summary, Prysm/blst"; per-run stage timers in `ablation/stages.md` and `ablation/raw/stages/` |
| Sec. 7, `tab:zen5-thread-budget`; App. `tab:zen5-prysm-main-paths` | `zen5-prysm/` | Zen 5 host, boost off; Go benchmark logs, five repetitions per size: `small-t{32,8,4}-*.log`, `mainpaths-t32-*.log` |
| Sec. 7, `tab:worker-cap` (start-up calibration) | `calibration/i3/`, `calibration/zen5/` | `parsed/exp3.md`: exhaustive plan sweep, calibration decisions, start-up cost |
| Sec. 7, block import (replay) | `block-import-replay/cpu-summary.md` | 128 mainnet blocks, ten repetitions per backend; per-block stage times in `analysis/` |
| Sec. 7, `tab:backfill-results` and completion time | `../traces/backfill/` | Zen 5 host |
| Sec. 7, flush interval and queue delay | `gossip-load/flush-interval/flush-table.md`, `gossip-load/queue-delay/` | queue delay = arrival of a valid item until its batch starts verification (`code/harnesses/queue-delay/queue_delay.py`) |
| Sec. 7, polluted load | `gossip-load/pollution/run1/`, `run2/` | `summary.md` per run; two runs per cell; per-cell batch data in `cells/` |
| Sec. 7, peer scoring | `gossip-load/peer-scoring/` | polluting peer rejected at its first invalid message; gossipsub publisher and flood publisher |
| Sec. 7, completion time (recovery) | `recovery-download-variance/runs.tsv` | two recoveries of the same `blst` node from one snapshot to one target slot (188 and 1,763 s) |
| Sec. 7, other clients | `other-clients/lighthouse/`, `other-clients/grandine/` | `python3 ../code/harnesses/clients-bench/summarize_clients.py other-clients` prints the medians and speedups; test logs in `other-clients/test-logs/` |
| Sec. 6, verdict equivalence and failure isolation | `validation/` | `results/campaign-*`: differential and lifecycle cases (range sizes, partitions, widths, failure positions, late rejections); `results/fuzz/`; `library-tests/`: native tests and sanitizers |
| Sec. 6, timing side channels | `timing/` | `static-audit/`: branch and index audit of the release archive; `dudect/`: fixed-vs-random coefficients per kernel and the variable-time control; `zero-digit-class/`: zero-dominated coefficient class |
| App. drand (`tab:drand`) | `drand/results/tables.md` | 4,096 beacons of the drand classic chain (`drand/data/`) |
| Sec. 7, hardware reach | `hardware-reach/` | release-asset download snapshot (2026-11-10) |
| App. six-client survey (`tab:clients-full`) | `client-survey/SIX-CLIENTS.md` | source locations of each client's batch-verification path |

Pollution runs: the matrix was run twice (`run1/`, `run2/`); at 2,400 requests/s with 1% randomly placed invalid
signatures, the 99th-percentile delay of valid items is 9.4 and 11.6 s with `blst` and 13.1 and 12.9 ms with AVXPoS.
