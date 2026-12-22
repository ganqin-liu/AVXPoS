# AVXPoS: artifact

This repository holds the code, scripts, and derived data behind every result of the paper *AVXPoS: Reducing
Consensus Verification Cost in Ethereum Proof-of-Stake Clients*. All AVXPoS numbers in the paper come from one
library version, the one in `code/library/`; `results/README.md` maps every table and figure to its files, and
`traces/check_paper_values.py` recomputes the trace-based values of the paper (all except the BLS shares without
overlaps of Sec. 6.5) and compares them with the printed ones.

```
code/library/        native AVX-512IFMA backend, kernel generators, measured schedules, tests, and the Prysm tree
                     with the AVXPoS integration (integration/prysm) and the privacy-preserving BLS tracer
code/base-backend/   parts of an earlier AVX-512 BLS backend that the library build uses as test oracle and reference
code/lighthouse/     Lighthouse v8.2.1 adapter (patch)
code/grandine/       Grandine 2.0.6 adapter (patch)
code/client-archive/ how the library archive is prepared for the two Rust clients, and their test scripts
code/tracer-tools/   trace analyzers and the scripts that run a traced mainnet node
code/harnesses/      the scripts and harnesses of every experiment in the paper (code/harnesses/README.md)
results/             measured data and parsed tables, one directory per experiment (results/README.md)
traces/              minimized release of the mainnet traces, and the check script (traces/README.md)
```

## Requirements

- x86-64 with AVX, AVX2, BMI2, ADX, and AVX-512F/DQ/BW/VL/IFMA, and operating-system support for the vector state
  (for example Intel Ice Lake or later client parts, AMD Zen 4/5). On other hosts the clients keep `blst` and never
  enter the AVXPoS backend.
- Linux, GCC 13.3 (the paper's builds), Go 1.25.8, Python 3.10 or later; Rust 1.95-1.97 for the Rust clients.

## Quick start: build and test the backend and the Prysm integration

```
export ARTIFACT=$PWD/code/base-backend            # reference backend used by the build and the tests
export CC=gcc-13                                  # any GCC 13.x
cd code/library
make check-generated                              # regenerates every generated kernel and compares it byte for byte
python3 scripts/build_prysm4.py --output-dir build/prysm4            # native library + Prysm test binaries
python3 scripts/build_prysm4.py --trace --skip-library --output-dir build/prysm4
python3 scripts/build_prysm4.py --race  --skip-library --output-dir build/prysm4
python3 scripts/validate_avxpos4.py --sanitizers --go-dir build/prysm4   # native tests, ASan/UBSan, Go tests
```

The library archive this builds, `build/go/libavxpos4_vms8.a`, built with GCC 13.3 on the reference host has SHA-256
`83e1e0fe4cdd228eaef6dd89ab8c8c8d133fcea73c550cd5c9d9cf00c91fe6fd`, the archive used for every AVXPoS result. Building the full beacon node: `build_prysm4.py --beacon`.

## Using the backend in Prysm

| Variable | Effect |
|---|---|
| `PRYSM_BLS_BACKEND=opt` | use AVXPoS (after the CPU-feature and OS vector-state checks); unset or `blst`: Prysm's production backend |
| `PRYSM_AVX_BATCH_WORKERS=N` / `calibrate` | worker count of `VerifyMultipleSignatures`; `calibrate` runs the opt-in start-up calibration of Sec. 3.2 and 6.3 (`PRYSM_CAL_*` tune it) |
| `PRYSM_AVX_AFFINE_AGG_WORKERS=N` | workers of public-key aggregation (FastAggregateVerify) |
| `PRYSM_BLS_TRACE_FILE=path` | enable the BLS tracer (one JSON line per call; fields in `traces/README.md`) |

The default worker plan is used everywhere in the paper unless a result says otherwise.

## Naming

`opt` in file names, labels, and scripts is the AVXPoS backend evaluated in the paper. Internal symbols such as `r52_*`
and `r48_*` name field-arithmetic representations inside the library. A few raw logs include an extra control arm
labelled `avx`, an earlier backend that the paper does not report. Scripts refer to the experiment hosts' directory
layout through variables: `$LIBRARY` is `code/library`, `$ARTIFACT` is `code/base-backend`, `$WORK` and `$WORK_ZEN5`
are the working directories of the experiments on the two hosts, and `$TRACE_ROOT` holds the node data.

## Hosts and measurement settings

- **Reference host:** Intel Core i3-1005G1 (Ice Lake, 2 cores / 4 threads), Ubuntu 22.04.5, GCC 13.3, Go 1.25.8,
  `GOMAXPROCS=4`. Go-level measurements run with turbo on; cycle-counted native benchmarks with turbo off, pinned to
  one core. CPU frequency: `intel_pstate` in active mode with hardware P-states and energy-performance preference
  `performance`, on AC power. The environment files record the governor name `powersave`, which under hardware
  P-states does not cap the clock; sampled clocks during timed runs are 3.4 GHz for `blst` and about 3.2-3.35 GHz for
  AVX-512 code (the core's AVX-512 frequency offset; `results/frequency/`).
- **Zen 5 host:** AMD Ryzen 9 9950X3D (16 cores / 32 threads), Ubuntu 24.04.4, GCC 13.3, Go 1.25.8; boost off and
  `performance` governor for the controlled benchmarks; the mainnet backfill and recovery runs used the host default
  (boost on) for both backends.
- Every timed run records its conditions (load before the run, turbo state, sampled clock) next to its log
  (`*.conditions`, `*.cond`, `*.mhz`, `environment.txt`).

## Versions

Prysm: `develop` after release v7.1.2 (the tree in `code/library/integration/prysm`); Lighthouse v8.2.1 (b263df5);
Grandine 2.0.6 (70a5c7e); `blst` v0.3.16 in all clients; mainnet runs against a local Geth execution client.
The validation campaign of Sec. 5 ran on the library before its last five commits (`c7c0737`); those commits add only
the opt-in worker calibration and leave the default path unchanged, and the library's own tests and sanitizer runs
pass on the released commit (`f8034b4`).

## Mainnet traces

The 14 raw trace files (2.54 GB) are not released: their per-call timestamps describe when one node received and
verified gossip. `traces/` instead holds per-slot, per-batch, and per-episode data, the SHA-256 of every
withheld file, and `check_paper_values.py`, which recomputes the trace-based values of the paper from these files, except the BLS
shares without overlaps (Sec. 6.5), which need per-call times.
The tracer and analyzers are released, so new traces can be collected on any node.
