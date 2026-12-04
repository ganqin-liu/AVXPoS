# AVX Bridge

This directory contains the cgo bridge between Prysm's Go BLS package and the
native AVX/AVX-512 BLS12-381 backend. In the paper's terminology, this is the
boundary between the client-level software layer and the optimized
cryptographic backend.

## Main Files

- `bridge.go`: Go-facing wrappers, worker-range planning, context merging, and
  exported helpers used by the modified Prysm BLS package.
- `bridge.h` and `bridge.c`: C ABI used by cgo.
- `src_*.c`: local bridge compilation units that include or wrap backend
  kernels from the repository root.

## Verification Paths

The modified Prysm package calls the bridge through three main families:

- `VerifyMinPkAffine`: single-signature verification over already-decompressed
  affine inputs. This is also used after FastAggregateVerify has reduced many
  public keys to one aggregate public key.
- `AggregateVerifyMinPkAffine`: aggregate signature verification over one
  signature, many public keys, and distinct messages.
- `MultipleAggregateVerifyMinPkCompressedSigs`: randomized multi-message
  verification over compressed signatures, affine public keys, messages, and
  one 64-bit scalar per input.

## Scheduling Policy

`AggregateVerifyMinPkAffine` uses 8-aligned range splitting for pairing work.
The final worker owns the tail when the input count is not divisible by 8.

`MultipleAggregateVerifyMinPkCompressedSigs` uses a more adaptive split:
1, 2, 4, 8, 12, 16, 24, then multiples of 8. These sizes match the native
selectors and avoid forcing every Go worker to receive a full 8-lane batch
when the client-level scheduler cannot supply enough work.

## Ownership Rules

Go owns the input slices and temporary buffers. Native code owns opaque pairing
contexts and P1/P2 accumulators returned by the bridge constructors. Every
native context or accumulator created by `bridge.go` is freed after the range
has been merged or after an error path returns.

## Runtime Availability

The bridge is compiled for an explicit AVX-512IFMA feature set rather than for
the build host's complete `-march=native` target. At process startup, Prysm
checks CPUID and the operating system's enabled vector state for AVX, AVX2,
BMI2, ADX, and AVX-512F/DQ/BW/VL/IFMA. If any feature is unavailable, an
`avx` backend request resolves to `blst` before a function in this package is
called. This makes one bridge-enabled binary safe to deploy across a
heterogeneous x86-64 fleet; only compatible hosts enter the native backend.

## Diagnostics

`BatchPlanForTesting` and `MAVBatchPlanForTesting` expose the range split logic
to Go tests and benchmarks. `CgoNoop` is used only to estimate cgo call
overhead in diagnostic benchmarks.
