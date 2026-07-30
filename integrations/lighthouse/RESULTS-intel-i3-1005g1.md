# Preliminary Lighthouse results on Intel Ice Lake

Date: 2026-07-31

This is a portability and integration measurement, not a replacement for the
paper's primary Zen 5 evaluation.

## Platform

- CPU: Intel Core i3-1005G1 (Ice Lake), 2 cores / 4 hardware threads
- ISA: AVX-512F/DQ/BW/VL/IFMA
- Governor: `powersave`
- OS: Ubuntu 22.04.5, Linux 6.8
- Rust: 1.97.1
- Lighthouse: v8.2.1, commit
  `b263df596671a2bd42bf1034e1cdc8188ba8a9b0`
- Lighthouse blst dependency: 0.3.16

Each entry is the median of two release-mode runs. Each run calibrated enough
iterations for approximately one second per batch size. Setup and signature
generation are outside the timed region. The timed region is Lighthouse's
public `verify_signature_sets` path, including random-scalar generation,
per-set public-key aggregation, normalization, scheduling, the Rust/C
boundary, and the selected cryptographic backend.

## One signer per SignatureSet

| Batch | blst median (ms) | AVXPoS median (ms) | Speedup |
| ---: | ---: | ---: | ---: |
| 1 | 4.411 | 3.105 | 1.42× |
| 2 | 4.876 | 3.586 | 1.36× |
| 4 | 6.392 | 4.918 | 1.30× |
| 8 | 10.012 | 6.065 | 1.65× |
| 16 | 17.239 | 9.836 | 1.75× |
| 32 | 31.282 | 16.476 | 1.90× |
| 64 | 60.299 | 30.258 | 1.99× |
| 128 | 117.740 | 57.125 | 2.06× |
| 256 | 232.792 | 110.525 | 2.11× |
| 512 | 462.414 | 218.423 | 2.12× |

## Sixteen signers per SignatureSet

This configuration includes more client-side public-key aggregation work in
the timed region.

| Batch | blst median (ms) | AVXPoS median (ms) | Speedup |
| ---: | ---: | ---: | ---: |
| 8 | 10.360 | 6.517 | 1.59× |
| 32 | 33.043 | 18.041 | 1.83× |
| 128 | 124.445 | 63.242 | 1.97× |

## Integration finding

The first single-context prototype reached only about 1.12× at large batch
sizes. Lighthouse's blst baseline uses multiple worker contexts, so that
prototype compared multi-threaded blst with single-threaded AVXPoS.

The integrated version now:

1. partitions normalized inputs into width-adaptive ranges;
2. accumulates ranges in parallel native pairing contexts;
3. merges committed contexts before one final verification;
4. preserves 1/2/4-wide kernels instead of over-threading tiny batches; and
5. avoids repeating the signature subgroup check already performed by
   Lighthouse.

These client-boundary changes raise large-batch speedup to approximately
2.1× on this lower-end Intel platform. They are necessary parts of the
Lighthouse port rather than backend-only tuning.

## Validation

- Lighthouse `bls` test suite with `avxpos`: 38/38 passed.
- AVXPoS Rust adapter tests: 3/3 passed.
- Invalid `SignatureSet` batches continue to return `false` through
  Lighthouse's existing failure path.

For paper-quality numbers, increase the repetition count, pin CPU affinity and
governor, record temperature/frequency, and repeat on the target Intel server.
