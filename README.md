# AVXPoS Artifact

This repository is the implementation artifact for AVXPoS. It contains an
AVX/AVX-512 BLS12-381 backend, a cgo bridge, and a Prysm BLS integration that
routes selected Ethereum proof-of-stake verification paths through the AVX
backend instead of the default blst-only path.

The artifact is organized to support the paper's system-level claim: SIMD
primitive acceleration must be exposed through client-level batching and
scheduling before it becomes useful to production consensus workloads.

## What This Artifact Contains

- `src/`: C and AVX/AVX-512 kernels for BLS12-381 field arithmetic, G1/G2
  point operations, hash-to-curve support, subgroup checks, Miller loops,
  pairings, accumulation, and batch verification.
- `bindings/`: C headers and shared type declarations used by both the root C
  tests and the Prysm Go bridge.
- `src_blst/`: local blst reference/imported code used for compatibility,
  correctness checks, and baseline comparisons.
- `prysm-develop/crypto/bls/blst/`: modified Prysm BLS package. This is where
  backend selection, Go-side batching, worker scheduling, and benchmark entry
  points live.
- `prysm-develop/crypto/bls/blst/avxbridge/`: cgo boundary between Prysm and
  the AVX backend. See the directory README for the bridge-level call paths.
- `integrations/lighthouse/`: feature-gated Rust/C integration for Lighthouse
  v8.2.1, included as an appendix feasibility study rather than a primary
  implementation claim.
- `results/`: concise result summaries grouped by evaluation platform; raw
  traces and benchmark logs are intentionally excluded.
- `test_*.c`: root-level C correctness tests and cycle benchmarks for the
  low-level and mid-level kernels.
- `scripts/`: helper scripts for Prysm BLS tests, Go benchmarks, beacon-style
  rate sweeps, scalar-window tuning, static branch auditing, and dudect-style
  timing checks.

## Artifact Scope

The primary artifact supports four implementation and evaluation claims:

1. AVX/AVX-512 BLS12-381 kernels can accelerate the primitive operations used
   by BLS verification.
2. The backend provides width-adaptive 8/4/2/1 dispatch, plus range splitting
   policies for batch sizes that are not naturally SIMD-friendly.
3. Prysm can use the optimized backend through a software layer that preserves
   the existing Go-facing BLS APIs while reorganizing work into larger native
   batches.
4. End-to-end Go benchmarks can compare the modified AVX backend with Prysm's
   blst backend on the same verification paths.

The Lighthouse material separately maps its existing `SignatureSet` batches
to the native VMS interface. It is provided to make the Rust/C integration
point concrete, not as a second full-system contribution or performance
claim.

## Hardware and Software Requirements

Use a Linux x86-64 host with AVX, AVX2, BMI2, ADX, and AVX-512F/DQ/BW/VL/IFMA
for the optimized paths. The paper measurements were taken on an AMD Zen 5
platform. The Prysm bridge is compiled for this explicit ISA set and checks
CPUID plus OS-managed vector state at runtime. A binary deployed on a host that
lacks any required feature remains safe: its requested AVX backend resolves to
the portable `blst` backend before any AVXPoS native entry point is called.

The root C microbenchmark `makefile` intentionally retains `-march=native` for
host-specific benchmarking. Those standalone binaries are not deployment
artifacts and must be run only on a compatible host.

The root `makefile` defaults to:

```sh
CC=/opt/gcc-13.3/bin/gcc
CFLAGS=-O3 -fomit-frame-pointer -m64 -mbmi2 -fwrapv -mtune=native -march=native -z noexecstack -w
```

If GCC is installed elsewhere, pass `CC` explicitly:

```sh
make CC=/path/to/gcc
```

Prysm tests and benchmarks use `/usr/local/go/bin/go` when present and
otherwise fall back to `go` from `PATH`. The helper scripts also set
`CGO_CFLAGS_ALLOW='.*'`, which is required because the AVX bridge passes native
compiler flags through cgo.

Build the local blst dependency before compiling the artifact:

```sh
./build.sh
```

## Quick Start

From the repository root:

```sh
./build.sh
make -j
./test_avx8x1
./test_e1_2x
./test_e2_2x
./test_lowlevel_bench
./midlevelbench
./millerloopbench
./coreverifyalignbench
TRACES=2000 WARMUP=100 OUT=out/mav_dudect_smoke.md scripts/run_mav_dudect.sh
```

Run the Prysm BLS tests with the AVX backend:

```sh
scripts/run_prysm_go_bls_tests.sh
```

Compare the AVX and blst backends on the Go benchmark suite:

```sh
BACKENDS='avx blst' BENCHTIME=3s COUNT=3 scripts/run_prysm_go_bls_benchmarks.sh
```

Benchmark logs are written under `out/`, which is ignored by git.

Prepare the pinned Lighthouse feasibility integration with:

```sh
scripts/prepare_lighthouse_integration.sh /path/to/lighthouse
```

See `integrations/lighthouse/README.md` for the exact mapping, runtime fallback,
validation command, benchmark runner, and preliminary Intel Ice Lake results.

## Mapping to Paper Experiments

- Low-level SIMD kernel measurements: build with `make` and run
  `./test_lowlevel_bench`.
- Mid-level BLS operation measurements: run `./midlevelbench` and
  `./millerloopbench`.
- Native verification-path diagnostics: run `./coreverifyalignbench`.
- Static constant-time branch audit: run `scripts/audit_avx_branches.sh`.
- Dudect-style timing check for the fused MAV path: run
  `TRACES=100000 WARMUP=1000 N=8 scripts/run_mav_dudect.sh`.
- Prysm correctness checks: run `scripts/run_prysm_go_bls_tests.sh`.
- Prysm end-to-end backend comparison: run
  `BACKENDS='avx blst' scripts/run_prysm_go_bls_benchmarks.sh`.
- Beacon-style rate sweeps: run
  `BACKENDS='avx blst' scripts/run_prysm_beacon_rate_sweeps.sh`.

The most relevant Go benchmark for the paper's integrated verification paths is
`BenchmarkRealVerifyPath_BackendCompare`. It times the public Prysm BLS APIs,
not only the native C kernels, so its measurements include Go dispatch,
copying, cgo boundary costs, worker scheduling, and the AVX or blst backend.

## Mainnet Workload Tracing

The Prysm integration includes an opt-in anonymous JSONL tracer for measuring
real BLS batch shapes and verification costs. Tracing is disabled unless
`PRYSM_BLS_TRACE_FILE` is set. Events contain counts, fixed signature
categories, timings, backend selection, and outcomes. They never contain
signatures, public keys, messages, peer IDs, validator IDs, IP addresses, or
error strings.

The tracer covers:

- gossip batches before deduplication, after deduplication, and after
  same-message aggregation;
- timer- versus limit-triggered gossip flushes and queue-wait quantiles;
- `Verify`, `FastAggregateVerify`, and `VerifyMultipleSignatures`;
- `SignatureBatch` composition and verbose or gossip fallback costs; and
- checkpoint-backfill proposer-signature batches, which contain one distinct
  signing root per returned block; and
- dropped-event accounting when the non-blocking trace channel is full.

Prepare an isolated deployment directory and build the instrumented beacon
node:

```sh
export TRACE_ROOT=/home/lgq/mainnet-trace
scripts/prepare_mainnet_trace.sh
scripts/build_prysm_trace.sh
```

The build script prefers `/opt/gcc-13.3/bin/gcc` when present and otherwise
uses `gcc` from `PATH`. Set `CC_BIN` explicitly to override this selection.

Copy a verified Geth binary to `$TRACE_ROOT/bin/geth`, select and independently
verify a current mainnet checkpoint provider, then start Geth and Prysm in
separate terminals:

```sh
source scripts/mainnet_trace.env.example
scripts/run_geth_mainnet.sh
scripts/run_prysm_mainnet_trace.sh
```

The primary workload trace must use Prysm's default subnet policy. A separate,
clearly labeled stress run may pass `--subscribe-all-subnets` after the script,
but it must not be presented as a normal-node workload.

### Controlled transient recovery

The trace build also contains a disabled-by-default, one-shot recovery
experiment. It holds the first block observed after a configured trigger at
both gossip and request--response import paths while normal attestation
processing continues. The hold is limited to four slots. No queueing,
batching, validation, or backend policy is changed.

Choose a trigger far enough in the future for the restarted node to reach the
live head, then run with Prysm's default subnet policy:

```sh
export PRYSM_PENDING_RECOVERY_TRIGGER_UNIX=$(($(date +%s) + 600))
export PRYSM_PENDING_RECOVERY_DELAY_SLOTS=4
export TRACE_LABEL=pending-recovery-run1
scripts/run_prysm_mainnet_trace.sh --min-sync-peers=1
```

Repeat with a fresh trace filename for each episode. Summarize completed runs
over the 30-second post-release observation window with:

```sh
python3 scripts/analyze_pending_recovery.py \
  --output-dir out/pending_recovery \
  /home/lgq/mainnet-trace/traces/*pending-recovery-*.jsonl
```

The measured five-run result is recorded in
[`results/amd-ryzen-9-9950x3d/pending-recovery.md`](results/amd-ryzen-9-9950x3d/pending-recovery.md).

Check synchronization and trace progress:

```sh
scripts/check_mainnet_trace.sh
```

To collect the four one-hour baseline/stress configurations after an
unmeasured checkpoint-sync warmup, run:

```sh
RUN_SECONDS=3600 scripts/run_mainnet_trace_matrix.sh
```

The matrix runs `blst` and `avx` with Prysm's default subnet policy first,
then repeats both backends with `--subscribe-all-subnets`. It writes separate
traces and logs plus a `manifest.tsv` under `$TRACE_ROOT/runs/<UTC timestamp>`.

Analyze one or more completed JSONL files with the dependency-free analysis
script:

```sh
python3 scripts/analyze_bls_trace.py \
  --output-dir out/mainnet_trace \
  /home/lgq/mainnet-trace/traces/*.jsonl
```

The analyzer writes `summary.json`, `summary.md`, `batch_size_cdf.csv`, and
`slot_timeseries.csv`. When checkpoint-backfill events are present it also
writes `backfill_batches.csv`. Malformed or partial final lines are counted and
skipped unless `--strict` is used.

### Checkpoint-backfill matrix

Checkpoint backfill provides a production distinct-message
`VerifyMultipleSignatures` workload: Prysm joins each returned block's proposer
signature into one `SignatureBatch`, and every block has a different signing
root. The backfill matrix freezes a checkpoint-synced Prysm datadir and clones
that same snapshot for every backend and configured batch size. This prevents
an earlier run from advancing the database seen by a later run.

Stop any beacon node using `BASE_PRYSM_DATADIR`, then run:

```sh
export TRACE_ROOT=/home/lgq/mainnet-trace
export CHECKPOINT_SYNC_URL=https://mainnet.checkpoint.sigp.io

RUN_SECONDS=900 \
BACKENDS='blst avx' \
BACKFILL_BATCH_SIZES='32 64 128' \
BACKFILL_WORKERS=2 \
scripts/run_backfill_trace_matrix.sh
```

By default the runner starts Geth, briefly starts Prysm without backfill to
confirm the source datadir is at the consensus head, freezes the source, and
then runs each configuration sequentially with `--enable-backfill`. Set
`START_GETH=0` when an execution client is already running. Set
`BACKFILL_BASE_SNAPSHOT` to reuse an existing frozen snapshot and skip the
warmup copy. Per-configuration working datadirs are removed after a successful
run unless `KEEP_DATADIRS=1`; the frozen base snapshot and all traces, logs,
metrics, summaries, `comparison.csv`, and `comparison.md` remain under
`$TRACE_ROOT/runs/<matrix label>`.
The `RUN_SECONDS` measurement window starts only after the cloned node reaches
the configured consensus-head readiness condition, so peer discovery and
initial catch-up do not shorten later configurations.

The runner normally requires the beacon API to report `is_syncing=false`.
For a backfill-only host whose execution client is still snap-syncing,
`MAX_SYNC_DISTANCE` may admit a small, explicitly logged distance from the
live head (for example, `MAX_SYNC_DISTANCE=64`). This does not change the
frozen historical snapshot shared by the backend comparisons.

The configured batch size is a requested slot range, so missed proposal slots
make the actual VMS batch slightly smaller. The comparison therefore reports
both configured and observed batch sizes. Network throughput and peer behavior
remain uncontrolled; use the recorded batch verification time for backend
comparisons and treat verified blocks/s as a deployment observation. The
runner rejects ranges above mainnet's Deneb `MAX_REQUEST_BLOCKS_DENEB=128`
limit instead of generating peer retry traffic.

Our AMD Ryzen 9 9950X3D mainnet results and the Deneb request-range limitation
are recorded in
[`results/amd-ryzen-9-9950x3d/backfill.md`](results/amd-ryzen-9-9950x3d/backfill.md).

## Backend Selection and Tuning Knobs

Prysm backend selection is controlled by `PRYSM_BLS_BACKEND`:

```sh
cd prysm-develop
CGO_CFLAGS_ALLOW='.*' PRYSM_BLS_BACKEND=avx  go test ./crypto/bls/blst -run 'TestMultipleSignatureVerification$' -count=1 -v
CGO_CFLAGS_ALLOW='.*' PRYSM_BLS_BACKEND=blst go test ./crypto/bls/blst -run 'TestMultipleSignatureVerification$' -count=1 -v
```

`PRYSM_BLS_BACKEND=avx` is a request, not an unsafe force switch.  At process
startup the bridge checks CPUID plus OS-managed vector state for AVX, AVX2,
BMI2, ADX, and AVX-512F/DQ/BW/VL/IFMA.  A binary built with the AVX bridge and
deployed on a host that lacks any required feature automatically selects
`blst`; no AVXPoS native entry point is invoked.  The bridge uses an explicit
AVX-512IFMA compiler target rather than `-march=native`, so this runtime
contract also matches the emitted native instruction set.

Useful benchmark environment variables:

- `BACKENDS='avx blst'`: run scripts once per backend.
- `BENCH_REGEX='BenchmarkRealVerifyPath_BackendCompare$'`: select one Go
  benchmark.
- `BENCHTIME=3s` and `COUNT=3`: control Go benchmark duration and repetitions.
- `GOMAXPROCS=N`: set Go scheduler parallelism for benchmark runs.
- `PRYSM_AVX_BATCH_WORKERS=N`: override worker count for pairing batch ranges.
- `PRYSM_AVX_AFFINE_AGG_WORKERS=N`: override worker count for affine
  aggregation paths.
- `PRYSM_AVX_P2_UNCOMPRESS_FAST=1`: select the alternate P2 batch-uncompress
  path used for local experiments.

Prysm's inherited invalid-batch isolation path can be reproduced without
injecting invalid traffic into a network. The benchmark replaces one signature
with a correctly encoded signature over the wrong message, then measures the
initial batch rejection and the complete `VerifyVerbosely` diagnostic scan:

```sh
PKG=./crypto/bls \
BACKENDS='avx blst' \
BENCH_REGEX='^BenchmarkSignatureBatchFailurePath$' \
BENCHTIME=3s COUNT=5 \
./scripts/run_prysm_go_bls_benchmarks.sh
```

The `one-invalid-total` cases always perform exactly `n` fallback checks. A
malformed-encoding case is already covered by
`TestVerifyVerbosely_VerificationThrowsError`; it returns a decoding error and
does not represent the full cryptographic-rejection isolation path.
The AMD Ryzen 9 9950X3D measurement summary is recorded in
[`results/amd-ryzen-9-9950x3d/invalid-batch.md`](results/amd-ryzen-9-9950x3d/invalid-batch.md).

## Interpreting Results

Root C benchmarks report native-cycle or native-time costs for isolated
kernels. Go benchmarks report the cost of Prysm-level verification calls. These
numbers answer different questions and should not be mixed directly.

Single-signature verification is a diagnostic path. It crosses the Go/C
boundary but has no batch to amortize scheduling and conversion costs, so it is
expected to show a smaller speedup than FastAggregateVerify or
VerifyMultipleSignatures.

For fair backend comparisons, run both `avx` and `blst` on the same host, with
the same `GOMAXPROCS`, benchmark regex, benchmark time, and repetition count.

## Constant-Time Audit Helpers

The static audit script compiles the main AVX verification objects, extracts
selected functions with `objdump -d -Mintel`, and writes:

```sh
scripts/audit_avx_branches.sh
```

Outputs are generated under `out/ct_audit/` and
`docs/constant_time_branch_audit.md`. Branches controlled by public values
such as batch size, fixed loop counters, parsing validity, and error handling
must be reviewed separately from secret-dependent control flow.

The dudect-style helper measures the fused MultipleAggregateVerify C path:

```sh
TRACES=100000 WARMUP=1000 N=8 scripts/run_mav_dudect.sh
```

It compares fixed versus randomized `scalars64` inputs while keeping public
PKs, compressed signatures, messages, DST, batch size, and groupcheck flags
fixed. The generated report is `docs/mav_dudect_report.md`; use a smaller
`TRACES` value only for smoke tests.

## Troubleshooting

- `illegal instruction`: standalone C benchmark binaries are built with
  `-march=native` and must run on a compatible host. The Prysm bridge itself
  performs runtime feature detection and selects `blst` when AVXPoS is
  unavailable.
- cgo rejects compiler flags: export `CGO_CFLAGS_ALLOW='.*'`, or use the helper
  scripts, which set it automatically.
- Go results do not change after editing included C files: run
  `cd prysm-develop && go clean -cache` before re-running Go tests.
- GCC is not at `/opt/gcc-13.3/bin/gcc`: run `make CC=/path/to/gcc`.

## Cleanup

Remove generated root binaries and object files:

```sh
make clean
```

Generated logs under `out/` may be removed separately when no longer needed.
Generated reports under `docs/` are also local artifacts.
