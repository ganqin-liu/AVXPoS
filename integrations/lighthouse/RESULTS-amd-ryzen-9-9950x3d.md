# Lighthouse results on AMD Ryzen 9 9950X3D

These measurements exercise the feature-gated Lighthouse v8.2.1 integration
at commit `b263df596671a2bd42bf1034e1cdc8188ba8a9b0`.

## Platform

- CPU: AMD Ryzen 9 9950X3D, 16 cores / 32 hardware threads
- ISA: AVX-512F/DQ/BW/VL/IFMA
- OS: Ubuntu 24.04.4 LTS, Linux 6.17
- Rust: 1.97.1
- C compiler: GCC 13.3.0
- CPU boost: disabled; maximum frequency set to 4.3 GHz
- AVXPoS commit: `08fba14`

## Correctness

The adapter tests and Lighthouse BLS tests passed:

```text
avxpos_backend: 3 passed; 0 failed
bls:           38 passed; 0 failed
```

The BLS matrix includes valid and invalid `SignatureSet` cases. The commands
were:

```console
AVXPOS_ROOT=/home/lgq/mainnet-trace/src/AVXPoS \
  cargo test -p avxpos_backend
AVXPOS_ROOT=/home/lgq/mainnet-trace/src/AVXPoS \
  cargo test -p bls --features avxpos
```

## Release benchmark

Each table entry is the median of five independent process runs. Each process
calibrated repeated verification to approximately two seconds per batch size.
Timings include Lighthouse set traversal, public-key aggregation, randomized
scalar handling, fallback-object preparation, contiguous input construction,
native context and thread creation, and final verification.

| Batch | Signers/set | blst median (ms) | AVXPoS median (ms) | Speedup |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 1 | 0.892 | 0.695 | 1.28× |
| 2 | 1 | 0.941 | 0.844 | 1.11× |
| 4 | 1 | 1.024 | 1.092 | 0.94× |
| 8 | 1 | 1.272 | 1.299 | 0.98× |
| 16 | 1 | 1.824 | 1.631 | 1.12× |
| 32 | 1 | 2.542 | 2.297 | 1.11× |
| 64 | 1 | 4.429 | 3.620 | 1.22× |
| 128 | 1 | 8.043 | 6.620 | 1.21× |
| 256 | 1 | 15.461 | 12.025 | 1.29× |
| 512 | 1 | 29.911 | 22.931 | 1.30× |

With 16 public keys aggregated into each signature set:

| Batch | Signers/set | blst median (ms) | AVXPoS median (ms) | Speedup |
| ---: | ---: | ---: | ---: | ---: |
| 8 | 16 | 1.317 | 1.373 | 0.96× |
| 32 | 16 | 2.862 | 2.588 | 1.11× |
| 128 | 16 | 9.227 | 7.797 | 1.18× |

The primary command was:

```console
REPETITIONS=5 BENCH_MS=2000 \
OUTPUT_DIR=/home/lgq/lighthouse-benchmark-results-zen5 \
  scripts/run_lighthouse_bls_benchmarks.sh \
  /home/lgq/lighthouse-avxpos-v8.2.1
```

## Worker sweep

The default adapter derives a maximum worker count from available hardware
threads and the range size. A three-run, one-second sweep shows that the
randomized Lighthouse path needs multiple native contexts on this host. The
table reports the 512-set result.

| Workers | blst median (ms) | AVXPoS median (ms) | Speedup |
| ---: | ---: | ---: | ---: |
| 1 | 29.920 | 78.427 | 0.38× |
| 2 | 29.907 | 49.036 | 0.61× |
| 4 | 29.826 | 34.381 | 0.87× |
| 8 | 29.908 | 26.995 | 1.11× |
| 16 | 29.854 | 23.471 | 1.27× |
| default (32) | 29.911 | 22.931 | 1.30× |

The single-context path is slower because Lighthouse randomized verification
adds source-group scalar multiplication and this prototype eagerly prepares
the ordinary `blst` fallback representation. Parallel native contexts recover
the cost for larger batches. Thread creation is included in every timed call.

## Scope

This is a BLS-boundary microbenchmark, not an end-to-end Lighthouse node
throughput result. It demonstrates that the Rust client boundary transfers,
the existing semantic tests continue to pass, incompatible x86 hosts retain a
runtime fallback, and the integrated path obtains a measured benefit once
Lighthouse's existing batch is large enough. ARM builds use Lighthouse's
ordinary `blst` feature rather than compiling this x86-only adapter.
