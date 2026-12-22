# Experiment harnesses

One directory per experiment of the paper; the data each produced is in `results/` or `traces/` (see
`results/README.md`). The scripts are the ones that ran; they refer to the hosts' directory layout through `$LIBRARY`
(= `code/library`), `$ARTIFACT` (= `code/base-backend`), `$WORK` / `$WORK_ZEN5` (working directories), `$TRACE_ROOT`
(node data), `$LIGHTHOUSE` and `$GRANDINE` (patched client trees). Timed scripts wait for an idle host, record the run
conditions (load, turbo state, sampled clock) next to each log, and set turbo through
`/sys/devices/system/cpu/intel_pstate/no_turbo` (Intel) or `/sys/devices/system/cpu/cpufreq/boost` (AMD), which needs
`sudo`.

| Directory | Paper | Entry point | What it does |
|---|---|---|---|
| `prysm-bench/` | Sec. 6.1 and 6.2 (Tables 3 and 4), Sec. 6.7 frequency, Table 2 and App. C schedules | `run_all.sh`; `freq_zd.sh`, `window_zd.sh`; `frontend/measure_frontend.sh` | Prysm's public-API Go benchmarks for both backends (5 x 3 s, turbo on and off, small VMS sizes, single worker, worker sensitivity, failure path); C-level API and cycle-counted kernel benchmarks (`sched/src/`, `exp1-api/`), turbo off and pinned; parsers |
| `ablation/` | Sec. 6.2, Tables 3 and 5 | `build_ablation.sh`, `build_wrap.sh`, `run_ablation.sh` | one Prysm test binary with four arms selected at link time (`wrap/ablwrap.c`, GNU ld `--wrap`, no source change): `blst`, adapter with `blst` kernels, adapter with width-one AVXPoS kernels, full AVXPoS; stage timers; `tools/report_build_rev.py` writes `results/ablation/report_tables.md` |
| `calibration/` | Sec. 6.3 calibration | `build_exp3.sh`, `run_exp3.sh` (reference host), `../zen5/exp3_zen5e.sh` (Zen 5) | exhaustive sweep of the native range plans and ten fresh-process runs of the opt-in calibration (`PRYSM_AVX_BATCH_WORKERS=calibrate`); `parse_exp3.py` |
| `replay/` | Sec. 6.5, Table 7 | `src/run_replay_cpu.sh`, `src/replay_cpu_analyze.py` | replays 128 consecutive mainnet blocks (after 32 warm-up blocks) through Prysm's block-receive path from a fixed origin state, ten repetitions per backend in alternating order; checks post-state roots and rejects two tampered blocks; `inputs-manifest.json` lists the input hashes. `patches/0006-aux-bls-events.patch` also times key aggregation and signature decoding (and can return them to `blst`); `src/replay_decomp.py` splits the import-time difference (`results/block-import-replay/decomposition/`) |
| `node/live-node/` | Sec. 1, Sec. 6.5 (Table 7) | `run_t1.sh` (with `../mainnet_trace.env`), `t1stat.py` | traced one-hour windows of a mainnet beacon node (default and all-subnets subscriptions) |
| `node/backfill/` | Sec. 6.5 backfill | `run_backfill_opt.sh` | checkpoint backfill from a frozen checkpoint database, 128-block requests, two workers, until 100 verified batches |
| `node/recovery/` | Sec. 2.2 recovery episodes; Sec. 6.5 recovery | `run_recovery_opt.sh`; `run_recovery_snapshot.sh` | five controlled four-slot block delays (`PRYSM_PENDING_RECOVERY_*`); recovery from one saved database snapshot |
| `load/` | Sec. 6.6 (Table 8) | `scripts/run_flush_harness.sh`; `src/run_pollution_matrix.sh`, `scripts/i3_run_pollution_scoring.sh`, `scripts/i3_run_matrix_repeat.sh` | drives Prysm's real gossip batch verifier with seeded Poisson streams (`src/pollution_harness_test.go`; flush interval via `patches/0002-flush-interval-env.patch`), mixes in invalid signatures, and runs the peer-scoring tests (`src/polluter_scoring_test.go`); `src/analyze_pollution.py` |
| `queue-delay/` | Sec. 6.5 and 6.6 queue delay | `queue_delay.py`, `live_queue.py` | splits each valid item's latency at the start of its batch (harness cells); weighted queue waits from the tracer's per-batch fields (live node) |
| `clients-bench/` | Sec. 6.4 (Table 6) | `run_clients_bench_rev.sh`, `summarize_clients.py`; `client-path/` | each client's own signature-set benchmark at 1-512 sets (five repetitions; `rev` = AVXPoS); the clients' BLS and client-path tests, including Grandine's consensus-specification cases with every batch call checked against `blst` |
| `validation/` | Sec. 5 | `scripts/run_validation.sh` | the differential and lifecycle campaign, fuzzing, sanitizer and race builds; the tests themselves are in `code/library` (`tests/`, `integration/prysm/crypto/bls/blst/backend4_*_test.go`) |
| `timing/` | Sec. 5 timing tests | `build_lib.sh`, `audit/audit.py`, `dudect/run_all.sh`, `dudect/run_zero.sh` | static branch and index audit of the release archive; fixed-vs-random `dudect` per scalar-multiplication kernel and lane count, a zero-dominated coefficient class, and a variable-time control |
| `drand/` | Sec. 6.4 drand | `scripts/run_all.sh` | verifies 4,096 drand classic-chain beacons with each backend (`src/drand_bench.c`) |
| `zen5/` | Zen 5 results | `run_zen5_prysm2.sh`, `zen5_boostoff.sh` | the Prysm benchmarks at 32, 8, and 4 threads with boost disabled |
| `hardware-reach/` | additional data, not in the paper | `hardware_reach.py` | counts Linux x86-64 and arm64 release-binary downloads of Prysm and Lighthouse |
