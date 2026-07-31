# Lighthouse feasibility integration

This directory contains a feature-gated AVXPoS integration for Lighthouse
v8.2.1 (`b263df596671a2bd42bf1034e1cdc8188ba8a9b0`). It is intended to
demonstrate that client-aware batching transfers across a Go/C boundary
(Prysm) and a Rust/C boundary (Lighthouse), without changing either client's
consensus batching policy.

## What is integrated

Lighthouse already collects `SignatureSet` values before its final randomized
multi-aggregate verification. The patch replaces only that final backend call:

| Client concept | Normalized AVXPoS input |
| --- | --- |
| Aggregate signature in one `SignatureSet` | one compressed 96-byte signature |
| One or more signing keys | one aggregated compressed 48-byte public key |
| Signing root | one contiguous 32-byte message |
| Lighthouse random coefficient | one non-zero little-endian 64-bit scalar |

Lighthouse retains its existing signature subgroup checks. The native adapter
decompresses the normalized public keys and signatures without repeating that
check, then invokes the same width-adaptive `8n/8/4/2/1` multiple-signature
pairing path used by the Prysm integration. Larger batches are partitioned
across native pairing contexts and merged before one final verification.

The integration does not introduce a new queue or wait for a larger batch.
Consequently, it adds no batching latency. Invalid batches return `false` to
the existing Lighthouse caller, whose current per-item fallback and error
handling remain unchanged.

## Deployment behavior

The `avxpos` Cargo feature is opt-in. Even when it is compiled into an x86
binary, `avxpos_backend::available()` checks AVX-512F/DQ/BW/VL/IFMA at
runtime. On an older or otherwise incompatible x86 fleet member,
`verify_multiple` returns `None` and Lighthouse executes its unmodified `blst`
path. ARM builds omit this x86-only feature and use `blst`. This avoids
turning an x86 build-time optimization choice into an illegal-instruction
failure on heterogeneous x86 fleets.

## Prepare a Lighthouse tree

Clone or check out the pinned Lighthouse revision, then run:

```console
./scripts/prepare_lighthouse_integration.sh /path/to/lighthouse
```

This copies `avxpos_backend` into `crypto/`, adds it to the workspace, and
applies the small `crypto/bls` patch.

To compile and run Lighthouse's existing valid/invalid `SignatureSet` test
matrix:

```console
./scripts/test_lighthouse_integration.sh /path/to/lighthouse
```

Run the release-mode blst/AVXPoS comparison with:

```console
REPETITIONS=3 BENCH_MS=1500 \
  ./scripts/run_lighthouse_bls_benchmarks.sh /path/to/lighthouse
```

`SIZES`, `SIGNERS`, and `OUTPUT_DIR` customize the batch matrix. Preliminary
results from a two-core Intel Ice Lake laptop are in
`RESULTS-intel-i3-1005g1.md`; five-run results and a worker sweep on the
Ryzen 9 9950X3D evaluation host are in
`RESULTS-amd-ryzen-9-9950x3d.md`.

For a full Lighthouse binary, enable the dependency feature from the workspace:

```console
AVXPOS_ROOT=/path/to/AVXPoS \
  cargo build --release -p lighthouse --features bls/avxpos
```

## Scope of the evidence

This prototype establishes interface and semantic portability:

- the client boundary can be Rust/C rather than Go/C;
- Lighthouse's existing batch representation maps without changing its
  scheduling or consensus logic;
- the same native VMS kernel can consume both clients' normalized inputs;
- unsupported CPUs retain a portable runtime fallback.

The included measurements are BLS-boundary microbenchmarks, not end-to-end
Lighthouse node results. End-to-end throughput, batch-shape traces, Intel
frequency behavior, and production-node slot-budget impact should be measured
separately before making node-level quantitative claims.
