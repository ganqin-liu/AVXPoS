# Prysm main-path results on Intel Core i3-1005G1

## Platform and configuration

- CPU: Intel Core i3-1005G1 (Ice Lake), 2 physical cores / 4 hardware threads
- OS: Ubuntu 22.04.5 LTS, Linux 6.8.0-124-generic
- Toolchain: GCC 11.4.0, Go 1.25.8
- CPU policy: Intel P-state `powersave`; turbo disabled for the controlled
  comparison and enabled for the sensitivity experiment
- Affinity: logical CPUs 0--3
- Prysm concurrency: `GOMAXPROCS=4`
- AVXPoS workers: 4 for affine aggregation and multi-signature verification
- Width-one G1 doubling: vector formula (`P1_DBLVEC=1`)
- Compiler flags: `-O3 -march=native` plus the repository's AVX-512 flags

The AVXPoS correctness suite passed all six selected Prysm BLS tests before
benchmarking. Each reported main-path value is the median of five Go benchmark
repetitions with a 3-second benchmark time. Setup (key generation and signature
construction) is outside the timer; Prysm dispatch, Go buffer preparation, cgo,
worker scheduling, and native verification are inside it.

## Worker selection

All values are median latency in milliseconds. The VMS sweep uses
`BenchmarkRealVerifyPath_BackendCompare`; the FAV sweep uses the dedicated
worker benchmark.

| Workers | FAV, n=512 | VMS, n=1000 |
|---:|---:|---:|
| 1 | 2.772 | 608.478 |
| 2 | 2.629 | 313.542 |
| 3 | 2.584 | 304.034 |
| 4 | 2.573 | 275.783 |

Four workers are retained for both paths. FAV gains only 8% over one worker,
whereas VMS gains 2.21x because each worker owns independent pairing work.

## Prysm main paths

| Prysm API | Inputs | AVXPoS (ms) | Prysm/blst (ms) | Speedup |
|---|---:|---:|---:|---:|
| `SingleVerify` | 1 | 2.209 | 3.276 | 1.48x |
| `FastAggregateVerify` | 512 | 2.577 | 4.201 | 1.63x |
| `VerifyMultipleSignatures` | 1000 | 276.073 | 998.638 | 3.62x |

## Why AVXPoS remains faster

Intel documents that sustained AVX-512 can select a lower turbo-frequency
power level. This experiment disabled turbo, so that possible advantage was
removed before comparing the backends. A supplementary 10-second `perf stat`
run of VMS at n=1000 measured:

| Backend | ns/op | cycles / task-clock | Allocations/op |
|---|---:|---:|---:|
| AVXPoS | 276,960,692 | 1.190 GHz | 1,170 |
| Prysm/blst | 995,688,144 | 1.187 GHz | 5,606 |

The two backends therefore ran at effectively the same average frequency in
this no-turbo configuration. The gain instead comes from:

- `SingleVerify`: the Ice Lake build uses the width-one vector formula and
  avoids the baseline's Go-side allocation path.
- `FastAggregateVerify`: width-8 affine kernels aggregate 512 public keys, but
  the final pairing remains serial, limiting the gain.
- `VerifyMultipleSignatures`: decompression, subgroup checks, hash-to-curve,
  scalar multiplication, and Miller loops are distributed across SIMD lanes
  and four worker-local pairing contexts.

## Turbo-enabled sensitivity

To expose Intel's possible AVX-512 turbo-frequency behavior, the three
main-path measurements were repeated with turbo enabled. All other settings
were unchanged. The backend that ran first was alternated across five rounds;
each entry remains the median of five 3-second repetitions.

| Prysm API | Inputs | AVXPoS (ms) | Prysm/blst (ms) | Speedup |
|---|---:|---:|---:|---:|
| `SingleVerify` | 1 | 0.809 | 1.157 | 1.43x |
| `FastAggregateVerify` | 512 | 0.949 | 1.438 | 1.51x |
| `VerifyMultipleSignatures` | 1000 | 101.278 | 340.388 | 3.36x |

A 10-second turbo-enabled `perf stat` run of VMS at n=1000 measured:

| Backend | ns/op | cycles / task-clock | Allocations/op |
|---|---:|---:|---:|
| AVXPoS | 101,189,293 | 3.191 GHz | 1,169 |
| Prysm/blst | 341,651,299 | 3.377 GHz | 5,605 |

The AVXPoS instruction mix ran at a 5.5% lower effective frequency. This is
consistent with Intel's documented AVX-512 turbo behavior, although the
backends execute different instruction mixes and this is not a causal
microbenchmark of the frequency offset. Relative speedups narrowed from
1.48x/1.63x/3.62x without turbo to 1.43x/1.51x/3.36x with turbo, but remained
positive on all three paths. The experiment therefore shows both that the
wall-clock result survives an observable Intel frequency difference and that
deployment power policy should be reported.

Raw logs are generated under `out/prysm-intel-i3-main/` and are intentionally
excluded from version control.
