# Prysm main-path results on Intel Core i3-1005G1

## Platform and configuration

- CPU: Intel Core i3-1005G1 (Ice Lake), 2 physical cores / 4 hardware threads
- OS: Ubuntu 22.04.5 LTS, Linux 6.8.0-124-generic
- Toolchain: GCC 11.4.0, Go 1.25.8
- CPU policy: Intel P-state `powersave`; turbo disabled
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

Raw logs are generated under `out/prysm-intel-i3-main/` and are intentionally
excluded from version control.
