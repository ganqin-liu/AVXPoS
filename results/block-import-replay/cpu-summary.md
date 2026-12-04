# Replay CPU re-run: per-repetition metrics (measured blocks only; run-level medians with 95% bootstrap CI)

| backend | reps | blocks/rep | process CPU per block (ms) | CPU / wall | completion of measured blocks (s) | import p50 / p95 / p99 (ms) | peak RSS (MB) |
|---|---:|---:|---|---:|---|---|---:|
| blst | 10 | 128 | 362.8 [351.7, 373.3] | 1.66 | 27.9 [27.7, 28.1] | 109.3 / 258.0 / 992.8 | 15709 |
| opt | 10 | 128 | 315.5 [301.0, 318.5] | 1.55 | 26.0 [25.9, 26.3] | 97.3 / 238.2 / 972.6 | 15886 |

blst/opt: CPU per block 1.15x, completion 1.07x, p50 1.12x, p95 1.08x, p99 1.02x

Per repetition:
  blst-a rep1: cpu/block 351.7 ms, wall 27.8 s, p50 109.2, p99 991.5
  blst-a rep2: cpu/block 379.9 ms, wall 29.5 s, p50 112.5, p99 1237.3
  blst-a rep3: cpu/block 365.5 ms, wall 27.9 s, p50 108.7, p99 972.5
  blst-a rep4: cpu/block 373.7 ms, wall 28.2 s, p50 109.6, p99 1121.0
  blst-a rep5: cpu/block 361.3 ms, wall 27.8 s, p50 110.5, p99 994.2
  blst-b rep1: cpu/block 347.5 ms, wall 27.6 s, p50 108.3, p99 970.3
  blst-b rep2: cpu/block 363.8 ms, wall 27.7 s, p50 109.2, p99 999.8
  blst-b rep3: cpu/block 373.3 ms, wall 28.1 s, p50 110.0, p99 1134.5
  blst-b rep4: cpu/block 361.7 ms, wall 27.9 s, p50 109.3, p99 979.4
  blst-b rep5: cpu/block 343.2 ms, wall 27.4 s, p50 107.7, p99 953.3
  opt-a rep1: cpu/block 301.0 ms, wall 25.9 s, p50 96.0, p99 978.8
  opt-a rep2: cpu/block 314.9 ms, wall 26.0 s, p50 97.6, p99 962.9
  opt-a rep3: cpu/block 290.9 ms, wall 25.4 s, p50 94.1, p99 970.7
  opt-a rep4: cpu/block 326.8 ms, wall 26.9 s, p50 98.8, p99 1183.3
  opt-a rep5: cpu/block 316.5 ms, wall 26.1 s, p50 98.0, p99 960.9
  opt-b rep1: cpu/block 297.5 ms, wall 25.9 s, p50 97.3, p99 1002.7
  opt-b rep2: cpu/block 316.1 ms, wall 26.1 s, p50 94.4, p99 954.9
  opt-b rep3: cpu/block 311.8 ms, wall 25.9 s, p50 96.6, p99 974.5
  opt-b rep4: cpu/block 320.8 ms, wall 26.4 s, p50 97.3, p99 1162.5
  opt-b rep5: cpu/block 316.2 ms, wall 26.2 s, p50 98.5, p99 958.3
