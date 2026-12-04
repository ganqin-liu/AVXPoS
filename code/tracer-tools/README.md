# Trace analyzers and traced-node scripts

The tracer is part of the Prysm tree (`code/library/integration/prysm/crypto/bls/trace/`); it is enabled with
`PRYSM_BLS_TRACE_FILE=<path>` and writes one JSON line per BLS call or batch (fields: `traces/README.md`).

| File | Purpose |
|---|---|
| `analyze_bls_trace.py` | per-API, per-slot, gossip-batch, and backfill statistics of one trace (`summary.json`, `slot_timeseries.csv`, `batch_size_cdf.csv`); tests in `test_analyze_bls_trace.py` |
| `analyze_pending_recovery.py` | pending-attestation VMS calls after a controlled block delay (`traces/recovery/`) |
| `compare_backfill_runs.py` | per-batch backfill comparison of two runs |
| `run_geth_mainnet.sh`, `prepare_mainnet_trace.sh`, `check_mainnet_trace.sh`, `mainnet_trace.env.example` | local Geth and beacon-node setup for traced mainnet runs |
| `run_prysm_mainnet_trace.sh`, `run_mainnet_trace_matrix.sh`, `run_backfill_trace_matrix.sh`, `build_prysm_trace.sh` | traced runs of one or several configurations |
| `run_prysm_go_bls_benchmarks.sh`, `run_prysm_go_bls_tests.sh`, `run_prysm_beacon_rate_sweeps.sh` | Prysm BLS benchmarks and tests used by the harnesses |

These scripts were written for the Prysm tree layout of the earlier backend (`prysm-develop/`); with this artifact,
point them at `code/library/integration/prysm`.
