# Prysm Invalid-Batch Failure-Path Results

This document records the controlled invalid-batch experiment used in the
AVXPoS paper. It measures Prysm's public `SignatureBatch.VerifyVerbosely` path
without injecting invalid traffic into a network or changing Prysm's failure
policy.

## Setup

- CPU: AMD Ryzen 9 9950X3D, 16 physical cores / 32 hardware threads
- CPU boost: disabled
- Go: 1.25.8
- Artifact commit: `22c3c8d4`
- `GOMAXPROCS=32`
- Width-one G1 doubling: default scalar formula (`P1_DBLVEC=0`)
- Benchmark duration: 3 seconds, repeated 5 times per case

All table entries are medians of the five repetitions in milliseconds per
operation.

## Workload

Each batch contains distinct messages. The invalid variant replaces the middle
entry with a correctly encoded, subgroup-valid signature made by the expected
key over a different message. This avoids treating a cheap decoding error as a
cryptographic batch rejection. The benchmark reports three cases:

- `valid-total`: `VerifyVerbosely` accepts on its initial VMS call.
- `one-invalid-initial`: `Verify` performs only the rejecting VMS call.
- `one-invalid-total`: `VerifyVerbosely` performs the rejecting VMS call and
  Prysm's complete per-signature diagnostic scan.

Prysm does not stop the diagnostic scan after locating the bad entry, so the
full invalid case performs exactly `n` fallback checks regardless of the bad
entry's position. Malformed encoding is covered separately by
`TestVerifyVerbosely_VerificationThrowsError`; that case returns a decoding
error and does not enter this full isolation path.

## Results

| Inputs | Valid AVXPoS | Valid `blst` | Initial reject AVXPoS | Initial reject `blst` | Full invalid AVXPoS | Full invalid `blst` | Full-path speedup |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 32  | 1.249 | 1.683 | 1.253 | 1.682 | 19.053 | 22.513 | 1.18x |
| 128 | 1.896 | 4.056 | 1.895 | 4.050 | 72.769 | 86.037 | 1.18x |
| 874 | 6.913 | 21.014 | 6.870 | 20.998 | 491.593 | 578.591 | 1.18x |

Subtracting the initial rejection from the full invalid result isolates the
inherited diagnostic scan:

| Inputs | AVXPoS isolation | `blst` isolation | Isolation speedup |
|---:|---:|---:|---:|
| 32  | 17.800 | 20.831 | 1.17x |
| 128 | 70.874 | 81.987 | 1.16x |
| 874 | 484.724 | 557.594 | 1.15x |

The initial rejection costs approximately the same as a successful VMS call
and retains the batch-path speedup, which grows from 1.34x at 32 inputs to
3.06x at 874 inputs. The complete invalid path is instead dominated by `n`
single-signature checks, so its speedup converges to the smaller SingleVerify
gain and remains approximately 1.18x at every size.

Relative to a valid batch, full invalid diagnosis is 15.3x, 38.4x, and 71.1x
slower under AVXPoS at 32, 128, and 874 inputs, and 13.4x, 21.2x, and 27.5x
slower under `blst`. The larger AVXPoS ratio reflects its much faster valid VMS
path; its absolute invalid-path latency remains lower in every case. AVXPoS
therefore does not add a retry or amplify the number of fallback checks, but it
also does not remove Prysm's inherited O(n) fault-isolation cost. This result
characterizes that boundary and is not a denial-of-service mitigation claim.

## Reproduction

```sh
PKG=./crypto/bls \
BACKENDS='avx blst' \
BENCH_REGEX='^BenchmarkSignatureBatchFailurePath$' \
BENCHTIME=3s COUNT=5 GOMAXPROCS=32 \
./scripts/run_prysm_go_bls_benchmarks.sh
```

Raw outputs are retained in `results/invalid-batch/`:

- `bls-bench-avx-20260805-184855.log`
  (`sha256:b0133a11586a8305370da64c3970a4319db3acaa6b718d0c3f045ae811699321`)
- `bls-bench-blst-20260805-184855.log`
  (`sha256:002860db9f25cc9df1dcf6c0da4a87b9beb67aad830e2d8c4293f11a3224b3db`)
