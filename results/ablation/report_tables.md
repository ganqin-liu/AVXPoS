#### Ablation arms, GOMAXPROCS=4, turbo ON, median ms per VerifyMultipleSignatures call (5 x 3 s)

| n | blst (X1) | adapter + scalar BLST (X4) | adapter + width-one opt (X2p) | adapter + full opt (X3) | blst / full (X1/X3) | prod ELF blst (A1) | prod ELF opt (A3) | A1/A3 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.469 | 1.458 | 0.777 | 0.777 | 1.89x | 1.468 | 0.778 | 1.89x |
| 3 | 2.087 | 2.040 | 1.148 | 1.148 | 1.82x | 2.088 | 1.148 | 1.82x |
| 4 | 2.214 | 2.097 | 1.193 | 1.195 | 1.85x | 2.215 | 1.193 | 1.86x |
| 6 | 3.215 | 3.164 | 1.867 | 1.502 | 2.14x | 3.218 | 1.504 | 2.14x |
| 8 | 3.549 | 3.230 | 1.930 | 1.507 | 2.36x | 3.545 | 1.506 | 2.35x |
| 16 | 6.123 | 5.508 | 3.399 | 2.219 | 2.76x | 6.121 | 2.220 | 2.76x |
| 32 | 11.530 | 10.166 | 6.526 | 3.479 | 3.31x | 11.536 | 3.479 | 3.32x |
| 128 | 41.137 | 37.924 | 25.080 | 11.591 | 3.55x | 41.124 | 11.594 | 3.55x |
| 1000 | 312.114 | 293.847 | 197.438 | 90.849 | 3.44x | 312.046 | 90.191 | 3.46x |

Max CV over the 9 sizes (5 reps each): X1 0.20%, X4 0.18%, X2p 0.51%, X3 2.34%, A1 0.19%, A3 2.01%

#### Decomposition of the blst -> full speedup (one ELF: T1=X1, T4=X4, T2p=X2p, T3=X3)

| n | total T1/T3 | adapter only T1/T4 | single-instance opt kernels T4/T2p | cross-instance SIMD T2p/T3 | adapter share (time / log) | single-inst. share (time / log) | cross-inst. share (time / log) | recovered without cross-instance SIMD (T1-T2p)/(T1-T3) |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.89x | 1.007 | 1.878 | 0.999 | 2% / 1% | 99% / 99% | -0% / -0% | 100% |
| 3 | 1.82x | 1.023 | 1.777 | 1.000 | 5% / 4% | 95% / 96% | -0% / -0% | 100% |
| 4 | 1.85x | 1.056 | 1.758 | 0.999 | 11% / 9% | 89% / 91% | -0% / -0% | 100% |
| 6 | 2.14x | 1.016 | 1.695 | 1.244 | 3% / 2% | 76% / 69% | 21% / 29% | 79% |
| 8 | 2.36x | 1.099 | 1.674 | 1.281 | 16% / 11% | 64% / 60% | 21% / 29% | 79% |
| 16 | 2.76x | 1.112 | 1.620 | 1.532 | 16% / 10% | 54% / 48% | 30% / 42% | 70% |
| 32 | 3.31x | 1.134 | 1.558 | 1.875 | 17% / 11% | 45% / 37% | 38% / 52% | 62% |
| 128 | 3.55x | 1.085 | 1.512 | 2.164 | 11% / 6% | 43% / 33% | 46% / 61% | 54% |
| 1000 | 3.44x | 1.062 | 1.488 | 2.173 | 8% / 5% | 44% / 32% | 48% / 63% | 52% |

#### Acceptance cross-checks (ratios of medians)

| n | X1/A1 (blst, wrap vs prod ELF) | X3/A3 (opt, wrap vs prod ELF) | A3d/A3 (drift, 16 min apart) | final opt leaf / A3 | final blst leaf / A1 |
|---:|---:|---:|---:|---:|---:|
| 1 | 1.001 | 0.998 | 0.999 | 1.002 | 1.003 |
| 3 | 1.000 | 1.000 | 1.000 | 1.000 | 0.999 |
| 4 | 1.000 | 1.001 | 1.000 | 0.998 | 1.002 |
| 6 | 0.999 | 0.998 | 1.000 | 0.999 | 0.999 |
| 8 | 1.001 | 1.001 | 1.000 | 1.001 | 1.000 |
| 16 | 1.000 | 0.999 | 1.001 | 0.999 | 1.000 |
| 32 | 0.999 | 1.000 | 0.999 | 1.000 | 1.001 |
| 128 | 1.000 | 1.000 | 0.999 | 0.999 | 1.000 |
| 1000 | 1.000 | 1.007 | 1.002 | 0.954 (n=1024) | 1.023 (n=1024) |

#### Width-one regimes formed by the Go range plan (production ELF A*, X ELF X4e/X4z; mixed ELF ratios are labelled)

| n | X1 blst | W1 plan: A2e opt | W1 plan: X4e adapter+BLST | X1/X4e adapter | X4e/A2e opt width-one kernels [A vs X] | Z32 plan: A2z opt | Z32 plan: X4z adapter+BLST | X1/X4z adapter | X4z/A2z opt kernels [A vs X] | A2e/A3 cost of W1 plan | A2z/A3 cost of Z32 plan |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.469 | 0.778 | 1.457 | 1.008 | 1.872 | 0.778 | 1.457 | 1.008 | 1.872 | 1.000 | 1.000 |
| 3 | 2.087 | 1.148 | 2.039 | 1.023 | 1.777 | 1.148 | 2.039 | 1.024 | 1.776 | 0.999 | 1.000 |
| 4 | 2.214 | 1.193 | 2.096 | 1.056 | 1.757 | 1.193 | 2.097 | 1.056 | 1.757 | 0.999 | 1.000 |
| 6 | 3.215 | 1.790 | 3.202 | 1.004 | 1.789 | 1.792 | 3.217 | 0.999 | 1.795 | 1.190 | 1.192 |
| 8 | 3.549 | 1.945 | 3.429 | 1.035 | 1.763 | 1.944 | 3.429 | 1.035 | 1.764 | 1.292 | 1.291 |
| 16 | 6.123 | 3.453 | 6.072 | 1.008 | 1.758 | 3.456 | 6.086 | 1.006 | 1.761 | 1.555 | 1.557 |
| 32 | 11.530 | 6.423 | 11.340 | 1.017 | 1.766 | 6.750 | 11.360 | 1.015 | 1.683 | 1.846 | 1.940 |
| 128 | 41.137 | 24.273 | 42.900 | 0.959 | 1.767 | 14.845 | 38.486 | 1.069 | 2.592 | 2.094 | 1.280 |
| 1000 | 312.114 | 194.474 | 328.697 | 0.950 | 1.690 | 87.571 | 289.305 | 1.079 | 3.304 | 2.156 | 0.971 |

#### avx (paper `avx` backend) on the same production ELF

| n | A1 blst | A3avx avx (default plan) | A2e48 avx W1 plan | A2z48 avx Z32 plan | A1/A3avx | A2e48/A3avx | A3avx/A3 (avx vs opt) |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.468 | 1.050 | 1.051 | 1.050 | 1.399 | 1.002 | 1.348 |
| 3 | 2.088 | 1.552 | 1.551 | 1.552 | 1.345 | 0.999 | 1.351 |
| 4 | 2.215 | 1.606 | 1.604 | 1.608 | 1.379 | 0.999 | 1.346 |
| 6 | 3.218 | 1.767 | 2.595 | 2.588 | 1.821 | 1.468 | 1.175 |
| 8 | 3.545 | 1.835 | 2.745 | 2.748 | 1.932 | 1.496 | 1.219 |
| 16 | 6.121 | 2.583 | 5.001 | 4.998 | 2.370 | 1.936 | 1.163 |
| 32 | 11.536 | 4.084 | 9.442 | 9.448 | 2.825 | 2.312 | 1.174 |
| 128 | 41.124 | 13.759 | 35.969 | 17.525 | 2.989 | 2.614 | 1.187 |
| 1000 | 312.046 | 104.174 | 270.704 | 103.363 | 2.995 | 2.599 | 1.155 |

#### Thread-budget sensitivity: adapter arms with 3 ranges (= Prysm/blst's 3 workers at GOMAXPROCS=4), X ELF

| n | X1 blst (3 workers) | X4w3 adapter+BLST | X2pw3 adapter+width-one | X3w3 adapter+full | X1/X4w3 adapter | X4w3/X2pw3 single-inst. | X2pw3/X3w3 cross-inst. | X1/X3w3 total | adapter share (time) | X4w3/X4 (3 vs 4 ranges, BLST) | X3w3/X3 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.469 | 1.461 | 0.778 | 0.777 | 1.006 | 1.878 | 1.000 | 1.89x | 1% | 1.002 | 1.001 |
| 3 | 2.087 | 2.042 | 1.147 | 1.149 | 1.022 | 1.781 | 0.998 | 1.82x | 5% | 1.001 | 1.000 |
| 4 | 2.214 | 2.512 | 1.472 | 1.171 | 0.881 | 1.706 | 1.257 | 1.89x | -29% | 1.198 | 0.980 |
| 6 | 3.215 | 3.162 | 1.869 | 1.503 | 1.017 | 1.692 | 1.244 | 2.14x | 3% | 0.999 | 1.001 |
| 8 | 3.549 | 4.141 | 2.526 | 1.634 | 0.857 | 1.640 | 1.545 | 2.17x | -31% | 1.282 | 1.085 |
| 16 | 6.123 | 7.400 | 4.618 | 2.538 | 0.827 | 1.602 | 1.819 | 2.41x | -36% | 1.344 | 1.144 |
| 32 | 11.530 | 12.625 | 7.800 | 4.304 | 0.913 | 1.619 | 1.812 | 2.68x | -15% | 1.242 | 1.237 |
| 128 | 41.137 | 48.134 | 30.185 | 14.118 | 0.855 | 1.595 | 2.138 | 2.91x | -26% | 1.269 | 1.218 |
| 1000 | 312.114 | 323.617 | 205.296 | 95.234 | 0.964 | 1.576 | 2.156 | 3.28x | -5% | 1.101 | 1.048 |

#### Identical-input cross-check: `BenchmarkBackendFinal` (deterministic keys, in-process, workers=4, 1 s per leaf; median of 2 rounds per mode)

| n | blst leaf (all 6 runs) | opt leaf, mode blst (T4) | opt leaf, mode width1 (T2p) | opt leaf, mode native (T3) | T1/T3 | adapter share (time) | single-inst. share (time) | cross-inst. share (time) |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.473 | 1.457 | 0.779 | 0.777 | 1.90x | 2% | 97% | 0% |
| 3 | 2.087 | 2.039 | 1.148 | 1.148 | 1.82x | 5% | 95% | 0% |
| 4 | 2.213 | 2.098 | 1.192 | 1.197 | 1.85x | 11% | 89% | -0% |
| 6 | 3.217 | 3.160 | 1.873 | 1.503 | 2.14x | 3% | 75% | 22% |
| 8 | 3.545 | 3.228 | 1.931 | 1.508 | 2.35x | 16% | 64% | 21% |
| 16 | 6.126 | 5.504 | 3.394 | 2.222 | 2.76x | 16% | 54% | 30% |
| 32 | 11.544 | 10.207 | 6.499 | 3.484 | 3.31x | 17% | 46% | 37% |
| 128 | 41.111 | 38.132 | 25.189 | 11.543 | 3.56x | 10% | 44% | 46% |
| 1024 | 319.598 | 294.266 | 198.510 | 86.187 | 3.71x | 11% | 41% | 48% |

#### Turbo OFF (sensitivity; production ELF, A arms only)

| n | A1 blst | A3 opt | A2e opt W1 plan | A2z opt Z32 plan | A1/A3 off | A1/A3 on | A2e/A3 off | A2e/A3 on | A1(off)/A1(on) | A3(off)/A3(on) |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 4.212 | 2.112 | 2.109 | 2.117 | 1.99 | 1.89 | 0.999 | 1.000 | 2.87 | 2.71 |
| 3 | 5.960 | 3.067 | 3.070 | 3.071 | 1.94 | 1.82 | 1.001 | 0.999 | 2.85 | 2.67 |
| 4 | 6.396 | 3.215 | 3.219 | 3.215 | 1.99 | 1.86 | 1.001 | 0.999 | 2.89 | 2.69 |
| 6 | 9.192 | 3.989 | 4.953 | 4.947 | 2.30 | 2.14 | 1.242 | 1.190 | 2.86 | 2.65 |
| 8 | 10.107 | 4.060 | 5.248 | 5.261 | 2.49 | 2.35 | 1.293 | 1.292 | 2.85 | 2.70 |
| 16 | 17.563 | 5.970 | 9.271 | 9.257 | 2.94 | 2.76 | 1.553 | 1.555 | 2.87 | 2.69 |
| 32 | 32.971 | 9.425 | 17.245 | 17.235 | 3.50 | 3.32 | 1.830 | 1.846 | 2.86 | 2.71 |
| 128 | 118.110 | 31.201 | 67.975 | 39.960 | 3.79 | 3.55 | 2.179 | 2.094 | 2.87 | 2.69 |
| 1000 | 893.780 | 230.277 | 520.391 | 233.536 | 3.88 | 3.46 | 2.260 | 2.156 | 2.86 | 2.55 |

#### Turbo OFF (1.2 GHz), GOMAXPROCS=4, median ms

| n | blst (X1) | adapter + scalar BLST (X4) | adapter + width-one opt (X2p) | adapter + full opt (X3) | blst / full (X1/X3) | prod ELF blst (A1) | prod ELF opt (A3) | A1/A3 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 4.225 | 4.200 | 2.116 | 2.111 | 2.00x | 4.212 | 2.112 | 1.99x |
| 3 | 5.954 | 5.843 | 3.074 | 3.072 | 1.94x | 5.960 | 3.067 | 1.94x |
| 4 | 6.404 | 6.000 | 3.217 | 3.216 | 1.99x | 6.396 | 3.215 | 1.99x |
| 6 | 9.195 | 9.061 | 5.001 | 3.987 | 2.31x | 9.192 | 3.989 | 2.30x |
| 8 | 10.124 | 9.465 | 5.193 | 4.059 | 2.49x | 10.107 | 4.060 | 2.49x |
| 16 | 17.551 | 16.520 | 9.289 | 5.952 | 2.95x | 17.563 | 5.970 | 2.94x |
| 32 | 32.982 | 29.397 | 18.022 | 9.431 | 3.50x | 32.971 | 9.425 | 3.50x |
| 128 | 117.960 | 107.964 | 67.745 | 31.339 | 3.76x | 118.110 | 31.201 | 3.79x |
| 1000 | 894.471 | 834.078 | 524.933 | 230.379 | 3.88x | 893.780 | 230.277 | 3.88x |

Max CV over the 9 sizes (5 reps each): X1 0.34%, X4 0.65%, X2p 0.33%, X3 2.71%, A1 0.31%, A3 0.62%

#### Decomposition at turbo OFF (X ELF)

| n | total T1/T3 | adapter only T1/T4 | single-instance opt kernels T4/T2p | cross-instance SIMD T2p/T3 | adapter share (time / log) | single-inst. share (time / log) | cross-inst. share (time / log) | recovered without cross-instance SIMD (T1-T2p)/(T1-T3) |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 2.00x | 1.006 | 1.985 | 1.002 | 1% / 1% | 99% / 99% | 0% / 0% | 100% |
| 3 | 1.94x | 1.019 | 1.901 | 1.001 | 4% / 3% | 96% / 97% | 0% / 0% | 100% |
| 4 | 1.99x | 1.067 | 1.865 | 1.000 | 13% / 9% | 87% / 91% | 0% / 0% | 100% |
| 6 | 2.31x | 1.015 | 1.812 | 1.254 | 3% / 2% | 78% / 71% | 19% / 27% | 81% |
| 8 | 2.49x | 1.070 | 1.823 | 1.279 | 11% / 7% | 70% / 66% | 19% / 27% | 81% |
| 16 | 2.95x | 1.062 | 1.778 | 1.561 | 9% / 6% | 62% / 53% | 29% / 41% | 71% |
| 32 | 3.50x | 1.122 | 1.631 | 1.911 | 15% / 9% | 48% / 39% | 36% / 52% | 64% |
| 128 | 3.76x | 1.093 | 1.594 | 2.162 | 12% / 7% | 46% / 35% | 42% / 58% | 58% |
| 1000 | 3.88x | 1.072 | 1.589 | 2.279 | 9% / 5% | 47% / 34% | 44% / 61% | 56% |

#### GOMAXPROCS=1 (one range, one blst worker; no thread parallelism in any arm), median ms

| n | blst (X1) | adapter + scalar BLST (X4) | adapter + width-one opt (X2p) | adapter + full opt (X3) | blst / full (X1/X3) | prod ELF blst (A1) | prod ELF opt (A3) | A1/A3 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.472 | 1.461 | 0.788 | 0.789 | 1.86x | 1.464 | 0.787 | 1.86x |
| 3 | 2.790 | 2.758 | 1.585 | 1.242 | 2.25x | 2.764 | 1.240 | 2.23x |
| 4 | 3.447 | 3.409 | 1.984 | 1.319 | 2.61x | 3.418 | 1.319 | 2.59x |
| 6 | 4.755 | 4.697 | 2.781 | 1.797 | 2.65x | 4.725 | 1.795 | 2.63x |
| 8 | 6.083 | 6.015 | 3.576 | 1.999 | 3.04x | 6.039 | 2.004 | 3.01x |
| 16 | 11.424 | 11.314 | 6.769 | 3.455 | 3.31x | 11.353 | 3.459 | 3.28x |
| 32 | 22.240 | 21.926 | 13.124 | 6.245 | 3.56x | 22.027 | 6.246 | 3.53x |
| 128 | 85.939 | 85.590 | 51.332 | 23.186 | 3.71x | 85.980 | 23.209 | 3.70x |
| 1000 | 668.226 | 663.429 | 398.369 | 178.481 | 3.74x | 668.523 | 178.334 | 3.75x |

Max CV over the 9 sizes (5 reps each): X1 0.27%, X4 0.15%, X2p 0.09%, X3 0.12%, A1 0.22%, A3 0.56%

#### Decomposition at GOMAXPROCS=1 (X ELF: T1=X1, T4=X4, T2p=X2p, T3=X3)

| n | total T1/T3 | adapter only T1/T4 | single-instance opt kernels T4/T2p | cross-instance SIMD T2p/T3 | adapter share (time / log) | single-inst. share (time / log) | cross-inst. share (time / log) | recovered without cross-instance SIMD (T1-T2p)/(T1-T3) |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1.86x | 1.008 | 1.854 | 0.998 | 2% / 1% | 99% / 99% | -0% / -0% | 100% |
| 3 | 2.25x | 1.012 | 1.740 | 1.276 | 2% / 1% | 76% / 68% | 22% / 30% | 78% |
| 4 | 2.61x | 1.011 | 1.718 | 1.504 | 2% / 1% | 67% / 56% | 31% / 43% | 69% |
| 6 | 2.65x | 1.012 | 1.689 | 1.548 | 2% / 1% | 65% / 54% | 33% / 45% | 67% |
| 8 | 3.04x | 1.011 | 1.682 | 1.789 | 2% / 1% | 60% / 47% | 39% / 52% | 61% |
| 16 | 3.31x | 1.010 | 1.671 | 1.959 | 1% / 1% | 57% / 43% | 42% / 56% | 58% |
| 32 | 3.56x | 1.014 | 1.671 | 2.102 | 2% / 1% | 55% / 40% | 43% / 58% | 57% |
| 128 | 3.71x | 1.004 | 1.667 | 2.214 | 1% / 0% | 55% / 39% | 45% / 61% | 55% |
| 1000 | 3.74x | 1.007 | 1.665 | 2.232 | 1% / 1% | 54% / 39% | 45% / 61% | 55% |

| n | A2e opt W1 plan (G=1) | A3s opt single range (G=1) | A3 default (G=1) | A3/A3s | A2e/A3 |
|---:|---:|---:|---:|---:|---:|
| 1 | 0.789 | 0.789 | 0.787 | 0.998 | 1.002 |
| 3 | 1.189 | 1.241 | 1.240 | 1.000 | 0.959 |
| 4 | 1.464 | 1.318 | 1.319 | 1.001 | 1.110 |
| 6 | 1.894 | 1.794 | 1.795 | 1.001 | 1.055 |
| 8 | 2.289 | 2.004 | 2.004 | 1.000 | 1.142 |
| 16 | 6.804 | 3.464 | 3.459 | 0.999 | 1.967 |
| 32 | 13.224 | 6.246 | 6.246 | 1.000 | 2.117 |
| 128 | 27.232 | 23.219 | 23.209 | 1.000 | 1.173 |
| 1000 | 391.488 | 178.641 | 178.334 | 0.998 | 2.195 |

#### Miller loop: shared-accumulator (algorithmic) saving vs lanes, isolated `pb_opt`, one pinned core, turbo ON (median of 3 runs, us)

narrow(k) = single-instance loop over k pairs sharing one accumulator: k=1 136.6, k=2 229.5, k=3 322.6 us; linear fit narrow(k) ~ 43.6 + 93.0 k (extrapolated beyond k=3).

| n pairs | k x narrow(1) (width one, no sharing; = arm 2p) | narrow(n) extrapolated (sharing, no lanes) | sched(n) production opt (lanes + sharing) | BLST miller_loop_n(n) | total (k x narrow1)/sched | of which sharing (k x narrow1)/narrow(n) | of which lanes narrow(n)/sched | BLST/sched |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 2 | 273.3 | 229.6 | 229.8 | 491.1 | 1.19 | 1.19 | 1.00 | 2.14 |
| 3 | 409.9 | 322.6 | 322.8 | 687.4 | 1.27 | 1.27 | 1.00 | 2.13 |
| 4 | 546.5 | 415.6 (fit) | 399.9 | 883.7 | 1.37 | 1.32 | 1.04 | 2.21 |
| 6 | 819.8 | 601.5 (fit) | 562.2 | 1280.3 | 1.46 | 1.36 | 1.07 | 2.28 |
| 8 | 1093.1 | 787.5 (fit) | 702.8 | 1672.0 | 1.56 | 1.39 | 1.12 | 2.38 |
| 16 | 2186.1 | 1531.4 (fit) | 1250.8 | 3245.2 | 1.75 | 1.43 | 1.22 | 2.59 |
| 32 | 4372.3 | 3019.1 (fit) | 2232.9 | 6481.1 | 1.96 | 1.45 | 1.35 | 2.90 |
| 64 | 8744.5 | 5994.6 (fit) | 4179.4 | 12971.5 | 2.09 | 1.46 | 1.43 | 3.10 |

Single-instance kernels: Miller loop (one pair) opt 133.9 us vs BLST 293.7 us (2.19x); final exponentiation opt 235.5 us vs BLST 397.5 us (1.69x).

#### Worker-cap sweep (`PRYSM_AVX_BATCH_WORKERS`), opt, GOMAXPROCS=4, SmallBatches, median ms (CV)

| setting | n=2 | n=3 | n=4 | n=6 | n=8 |
|---|---:|---:|---:|---:|---:|
| K:blst | 1.666 (0.4%) | 2.088 (0.1%) | 2.216 (0.1%) | 3.218 (0.1%) | 3.549 (0.1%) |
| K:opt-w1 | 0.952 (0.2%) | 1.231 (0.2%) | 1.312 (0.1%) | 1.785 (0.1%) | 1.998 (0.2%) |
| K:opt-w2 | 0.954 (0.0%) | 1.132 (0.1%) | 1.171 (0.1%) | 1.552 (0.1%) | 1.635 (0.1%) |
| K:opt-w3 | 0.954 (0.0%) | 1.148 (0.1%) | 1.172 (0.1%) | 1.503 (0.0%) | 1.635 (0.1%) |
| K:opt-w4 | 0.954 (0.0%) | 1.147 (1.0%) | 1.193 (0.1%) | 1.504 (0.1%) | 1.506 (0.1%) |
| K:opt-wauto | 0.952 (0.2%) | 1.132 (0.0%) | 1.171 (0.1%) | 1.504 (0.0%) | 1.508 (0.0%) |

Fastest opt setting per n: n=2: w1, n=3: wauto, n=4: w2, n=6: w3, n=8: w4

#### Breakdown summary, opt (opt adapter + full), latency ms (share of wall)

| stage (opt, opt) | n=1 | n=3 | n=4 | n=6 | n=8 | n=16 | n=32 | n=128 | n=1000 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Go buffers + random scalars + entry/exit | 0.004 (0.5%) | 0.007 (0.6%) | 0.008 (0.7%) | 0.008 (0.5%) | 0.011 (0.7%) | 0.018 (0.8%) | 0.031 (0.9%) | 0.109 (0.9%) | 0.802 (0.9%) |
| ctx init + plan + goroutine launch | 0.000 (0.0%) | 0.005 (0.4%) | 0.005 (0.4%) | 0.005 (0.3%) | 0.005 (0.3%) | 0.005 (0.2%) | 0.005 (0.2%) | 0.006 (0.0%) | 0.008 (0.0%) |
| decompression | 0.038 (4.8%) | 0.060 (5.2%) | 0.062 (5.2%) | 0.087 (5.8%) | 0.079 (5.3%) | 0.085 (3.8%) | 0.132 (3.8%) | 0.562 (4.8%) | 4.544 (5.3%) |
| G2 subgroup check | 0.029 (3.8%) | 0.057 (4.9%) | 0.062 (5.2%) | 0.080 (5.3%) | 0.080 (5.3%) | 0.127 (5.7%) | 0.230 (6.6%) | 0.912 (7.9%) | 7.046 (8.2%) |
| hash-to-curve (+ normalization) | 0.116 (15.0%) | 0.230 (19.9%) | 0.236 (19.7%) | 0.307 (20.4%) | 0.293 (19.4%) | 0.498 (22.4%) | 0.849 (24.4%) | 3.388 (29.2%) | 26.319 (30.6%) |
| scalar multiplication G2 + G1 (+ normalization) | 0.074 (9.5%) | 0.153 (13.3%) | 0.159 (13.3%) | 0.212 (14.1%) | 0.209 (13.9%) | 0.327 (14.7%) | 0.517 (14.9%) | 2.068 (17.8%) | 16.238 (18.9%) |
| Miller loops (range terms) + GT accumulation | 0.137 (17.7%) | 0.240 (20.8%) | 0.255 (21.4%) | 0.408 (27.1%) | 0.423 (28.0%) | 0.754 (33.9%) | 1.305 (37.5%) | 4.141 (35.7%) | 30.349 (35.3%) |
| range glue | 0.000 (0.0%) | 0.001 (0.1%) | 0.001 (0.1%) | 0.001 (0.1%) | 0.001 (0.1%) | 0.001 (0.0%) | 0.001 (0.0%) | 0.015 (0.1%) | 0.143 (0.2%) |
| commits + merge tree + frees + sync | 0.001 (0.1%) | 0.019 (1.6%) | 0.025 (2.1%) | 0.018 (1.2%) | 0.026 (1.7%) | 0.026 (1.2%) | 0.026 (0.8%) | 0.029 (0.3%) | 0.034 (0.0%) |
| final verify: signature Miller loop | 0.134 (17.3%) | 0.135 (11.8%) | 0.137 (11.4%) | 0.135 (9.0%) | 0.136 (9.0%) | 0.136 (6.1%) | 0.136 (3.9%) | 0.138 (1.2%) | 0.141 (0.2%) |
| final verify: final exponentiation (+ GT combine) | 0.237 (30.6%) | 0.241 (20.9%) | 0.239 (20.0%) | 0.239 (15.9%) | 0.239 (15.9%) | 0.240 (10.8%) | 0.240 (6.9%) | 0.241 (2.1%) | 0.246 (0.3%) |
| final verify: glue | 0.004 (0.6%) | 0.005 (0.4%) | 0.005 (0.4%) | 0.005 (0.3%) | 0.005 (0.4%) | 0.005 (0.2%) | 0.006 (0.2%) | 0.006 (0.0%) | 0.006 (0.0%) |
| **total wall (instrumented)** | **0.776** | **1.151** | **1.194** | **1.505** | **1.508** | **2.221** | **3.476** | **11.615** | **85.876** |
| X3 median (5 x 3 s, uninstrumented) | 0.777 | 1.148 | 1.195 | 1.502 | 1.507 | 2.219 | 3.479 | 11.591 | 90.849 |

#### Breakdown summary, Prysm/blst, latency ms (share of wall; parallel part apportioned by CPU)

| stage (Prysm/blst) | n=1 | n=3 | n=4 | n=6 | n=8 | n=16 | n=32 | n=128 | n=1000 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| decompression | 0.036 (2.5%) | 0.052 (2.5%) | 0.067 (3.0%) | 0.109 (3.4%) | 0.135 (3.8%) | 0.275 (4.5%) | 0.554 (4.8%) | 2.049 (5.0%) | 15.829 (5.1%) |
| per-item aggregate (subgroup + hash + scalar mults + buffered Miller) | 0.419 (28.5%) | 0.771 (37.0%) | 0.860 (38.8%) | 1.497 (46.6%) | 1.700 (47.9%) | 3.474 (56.7%) | 10.129 (87.8%) | 37.478 (91.1%) | 292.630 (93.8%) |
| commit (Miller of buffered pairs) | 0.300 (20.4%) | 0.555 (26.6%) | 0.580 (26.2%) | 0.895 (27.9%) | 0.976 (27.5%) | 1.669 (27.2%) | 0.042 (0.4%) | 0.894 (2.2%) | 1.038 (0.3%) |
| context init + merge | 0.000 (0.0%) | 0.006 (0.3%) | 0.004 (0.2%) | 0.005 (0.2%) | 0.004 (0.1%) | 0.005 (0.1%) | 0.004 (0.0%) | 0.004 (0.0%) | 0.004 (0.0%) |
| Go: random scalars | 0.007 (0.5%) | n/a (no pprof at this n) | n/a (no pprof at this n) | n/a (no pprof at this n) | 0.017 (0.5%) | n/a (no pprof at this n) | 0.075 (0.6%) | n/a (no pprof at this n) | 1.410 (0.5%) |
| Go: scheduler / allocation / glue | 0.006 (0.4%) | n/a (no pprof at this n) | n/a (no pprof at this n) | n/a (no pprof at this n) | 0.015 (0.4%) | n/a (no pprof at this n) | 0.030 (0.3%) | n/a (no pprof at this n) | 0.353 (0.1%) |
| final verify (signature Miller + final exp.) | 0.703 (47.8%) | 0.703 (33.7%) | 0.704 (31.8%) | 0.706 (22.0%) | 0.703 (19.8%) | 0.702 (11.5%) | 0.703 (6.1%) | 0.702 (1.7%) | 0.702 (0.2%) |
| **total wall (instrumented)** | **1.471** | **2.087** | **2.214** | **3.213** | **3.549** | **6.125** | **11.535** | **41.128** | **311.966** |
| X1 median (5 x 3 s, uninstrumented) | 1.469 | 2.087 | 2.214 | 3.215 | 3.549 | 6.123 | 11.530 | 41.137 | 312.114 |

#### Which stages gain from cross-instance lanes: native CPU per VMS call, width1 vs native (same ranges, X ELF stage timers)

| stage | n=8: native / width1 CPU ms (ratio) | n=16: native / width1 CPU ms (ratio) | n=32: native / width1 CPU ms (ratio) | n=128: native / width1 CPU ms (ratio) | n=1000: native / width1 CPU ms (ratio) |
|---|---:|---:|---:|---:|---:|
| decompression (G2 signatures) | 0.300 / 0.472 (1.57x) | 0.323 / 0.962 (2.98x) | 0.514 / 1.935 (3.77x) | 2.176 / 7.770 (3.57x) | 17.551 / 59.133 (3.37x) |
| subgroup check (G2 signatures) | 0.303 / 0.460 (1.52x) | 0.484 / 0.927 (1.92x) | 0.896 / 1.885 (2.10x) | 3.534 / 7.732 (2.19x) | 27.214 / 59.194 (2.18x) |
| hash-to-curve (G2) | 1.069 / 1.674 (1.57x) | 1.850 / 3.346 (1.81x) | 3.240 / 6.730 (2.08x) | 12.915 / 28.677 (2.22x) | 100.112 / 239.912 (2.40x) |
| hash point normalization (batch to affine) | 0.038 / 0.061 (1.62x) | 0.049 / 0.121 (2.46x) | 0.072 / 0.241 (3.34x) | 0.209 / 0.960 (4.59x) | 1.548 / 7.553 (4.88x) |
| scalar mult G2 signatures (+ lane sum) | 0.481 / 0.694 (1.44x) | 0.810 / 1.387 (1.71x) | 1.449 / 2.778 (1.92x) | 5.765 / 11.298 (1.96x) | 44.632 / 91.268 (2.04x) |
| scalar mult G1 keys | 0.283 / 0.424 (1.50x) | 0.408 / 0.848 (2.08x) | 0.527 / 1.685 (3.20x) | 2.154 / 6.702 (3.11x) | 17.463 / 51.967 (2.98x) |
| G1 normalization (batch to affine) | 0.027 / 0.048 (1.80x) | 0.031 / 0.096 (3.05x) | 0.040 / 0.196 (4.91x) | 0.091 / 0.744 (8.19x) | 0.625 / 5.783 (9.25x) |
| Miller loops (range terms) | 1.599 / 1.888 (1.18x) | 2.877 / 3.779 (1.31x) | 5.095 / 7.539 (1.48x) | 16.040 / 29.612 (1.85x) | 117.178 / 230.868 (1.97x) |
| GT accumulation into context | 0.000 / 0.014 | 0.000 / 0.042 | 0.000 / 0.098 | 0.000 / 0.434 | 0.049 / 3.548 (72.98x) |
| range glue (padding, copies, Jacobian adds, loop) | 0.003 / 0.022 (6.62x) | 0.003 / 0.058 (17.38x) | 0.003 / 0.130 (43.24x) | 0.057 / 0.572 (10.00x) | 0.553 / 4.680 (8.46x) |
| range kernel total (avxpos4_vms8_accumulate) | 4.102 / 5.755 (1.40x) | 6.835 / 11.565 (1.69x) | 11.836 / 23.217 (1.96x) | 42.941 / 94.500 (2.20x) | 326.926 / 753.906 (2.31x) |

#### Modelled correction of the cross-instance share for algorithmic batching (estimate; see method)

| n | X2p measured ms | algorithmic batching restored (wall ms): Miller sharing / normalisation / GT products / per-call glue | X2p' = X2p minus that | upper-bound cross-inst. share (T2p-T3)/(T1-T3) | lanes-only estimate (T2p'-T3)/(T1-T3) | single-inst. + batching (T4-T2p')/(T1-T3) | adapter (T1-T4)/(T1-T3) |
|---:|---:|---|---:|---:|---:|---:|---:|
| 8 | 1.930 | 0.079 (k=2, x1.19) / 0.012 / 0.004 / 0.005 | 1.830 | 21% | 16% | 69% | 16% |
| 16 | 3.399 | 0.232 (k=4, x1.32) / 0.035 / 0.011 / 0.014 | 3.107 | 30% | 23% | 61% | 16% |
| 32 | 6.526 | 0.540 (k=8, x1.39) / 0.083 / 0.025 / 0.033 | 5.844 | 38% | 29% | 54% | 17% |
| 128 | 25.080 | 2.401 (k=32, x1.45) / 0.368 / 0.114 / 0.135 | 22.062 | 46% | 35% | 54% | 11% |
| 1000 | 197.438 | 18.854 (k=64, x1.46) / 2.899 / 0.909 / 1.072 | 173.704 | 48% | 37% | 54% | 8% |

#### Stage-timer overhead (instrumented ns/op vs uninstrumented X ELF median at the same n and mode)

| run | instrumented ms | reference | reference ms | ratio |
|---|---:|---|---:|---:|
| S:blst-native-default-n1000 | 311.966 | X1 | 312.114 | 1.000 |
| S:blst-native-default-n128 | 41.128 | X1 | 41.137 | 1.000 |
| S:blst-native-default-n16 | 6.125 | X1 | 6.123 | 1.000 |
| S:blst-native-default-n1 | 1.471 | X1 | 1.469 | 1.001 |
| S:blst-native-default-n32 | 11.535 | X1 | 11.530 | 1.000 |
| S:blst-native-default-n3 | 2.087 | X1 | 2.087 | 1.000 |
| S:blst-native-default-n4 | 2.214 | X1 | 2.214 | 1.000 |
| S:blst-native-default-n6 | 3.213 | X1 | 3.215 | 0.999 |
| S:blst-native-default-n8 | 3.549 | X1 | 3.549 | 1.000 |
| S:opt-blst-default-n32 | 10.197 | X4 | 10.166 | 1.003 |
| S:opt-blst-default-n8 | 3.244 | X4 | 3.230 | 1.004 |
| S:opt-native-Z32-n32 | 6.437 | A2z | 6.750 | 0.954 |
| S:opt-native-Z32-n8 | 1.950 | A2z | 1.944 | 1.003 |
| S:opt-native-default-n1000 | 85.876 | X3 | 90.849 | 0.945 |
| S:opt-native-default-n128 | 11.615 | X3 | 11.591 | 1.002 |
| S:opt-native-default-n16 | 2.221 | X3 | 2.219 | 1.001 |
| S:opt-native-default-n1 | 0.776 | X3 | 0.777 | 0.999 |
| S:opt-native-default-n32 | 3.476 | X3 | 3.479 | 0.999 |
| S:opt-native-default-n3 | 1.151 | X3 | 1.148 | 1.003 |
| S:opt-native-default-n4 | 1.194 | X3 | 1.195 | 0.999 |
| S:opt-native-default-n6 | 1.505 | X3 | 1.502 | 1.002 |
| S:opt-native-default-n8 | 1.508 | X3 | 1.507 | 1.001 |
| S:opt-width1-default-n1000 | 197.067 | X2p | 197.438 | 0.998 |
| S:opt-width1-default-n128 | 25.275 | X2p | 25.080 | 1.008 |
| S:opt-width1-default-n16 | 3.404 | X2p | 3.399 | 1.001 |
| S:opt-width1-default-n32 | 6.424 | X2p | 6.526 | 0.984 |
| S:opt-width1-default-n8 | 1.937 | X2p | 1.930 | 1.004 |

**opt (opt, adapter + full), n=1: wall 0.776 ms per call** (instrumented ELF; 1750 timed calls; native window 0.772 ms, outside 4.2 us)

| stage | phase | latency ms | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| Go: buffer construction (copy sigs, pks) [pprof] | serial | 0.0000 | 0.0% | - |
| Go: random scalar generation [pprof] | serial | 0.0010 | 0.1% | - |
| Go: entry/exit, pools, allocation, last free (remainder) | serial | 0.0032 | 0.4% | - |
| context init + plan + goroutine launch (ph0) | serial | 0.0002 | 0.0% | - |
| decompression (G2 signatures) | parallel | 0.0376 | 4.8% | 0.0376 |
| subgroup check (G2 signatures; G1 keys: 0 by design) | parallel | 0.0294 | 3.8% | 0.0294 |
| hash-to-curve (G2) | parallel | 0.1119 | 14.4% | 0.1119 |
| hash-to-curve: batch normalization | parallel | 0.0044 | 0.6% | 0.0044 |
| scalar multiplication G2 (+ lane sum) | parallel | 0.0446 | 5.7% | 0.0446 |
| scalar multiplication G1 | parallel | 0.0253 | 3.3% | 0.0253 |
| scalar multiplication G1: batch normalization | parallel | 0.0036 | 0.5% | 0.0036 |
| Miller loops (range terms) | parallel | 0.1374 | 17.7% | 0.1374 |
| range glue (padding, copies, adds) | parallel | 0.0004 | 0.0% | 0.0004 |
| commits + merge tree + frees + channel sync (ph2) | serial | 0.0011 | 0.1% | 0.0000 |
| final verify: signature-term Miller loop | serial | 0.1345 | 17.3% | 0.1345 |
| final verify: GT combine + final exponentiation | serial | 0.2375 | 30.6% | 0.2375 |
| final verify: glue (to-affine, conj.) | serial | 0.0043 | 0.6% | 0.0043 |
| **total** | | **0.776** | 100% | |

**opt (opt, adapter + full), n=3: wall 1.151 ms per call** (instrumented ELF; 1400 timed calls; native window 1.145 ms, outside 6.6 us)

| stage | phase | latency ms | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| Go: buffers + random scalars + entry/exit (outside native window) | serial | 0.0066 | 0.6% | - |
| context init + plan + goroutine launch (ph0) | serial | 0.0047 | 0.4% | - |
| decompression (G2 signatures) | parallel | 0.0595 | 5.2% | 0.1444 |
| subgroup check (G2 signatures; G1 keys: 0 by design) | parallel | 0.0568 | 4.9% | 0.1378 |
| hash-to-curve (G2) | parallel | 0.2209 | 19.2% | 0.5359 |
| hash-to-curve: batch normalization | parallel | 0.0086 | 0.7% | 0.0209 |
| scalar multiplication G2 (+ lane sum) | parallel | 0.0883 | 7.7% | 0.2142 |
| scalar multiplication G1 | parallel | 0.0586 | 5.1% | 0.1421 |
| scalar multiplication G1: batch normalization | parallel | 0.0065 | 0.6% | 0.0157 |
| Miller loops (range terms) | parallel | 0.2398 | 20.8% | 0.5817 |
| range glue (padding, copies, adds) | parallel | 0.0009 | 0.1% | 0.0022 |
| commits + merge tree + frees + channel sync (ph2) | serial | 0.0187 | 1.6% | 0.0103 |
| final verify: signature-term Miller loop | serial | 0.1354 | 11.8% | 0.1354 |
| final verify: GT combine + final exponentiation | serial | 0.2411 | 20.9% | 0.2411 |
| final verify: glue (to-affine, conj.) | serial | 0.0047 | 0.4% | 0.0047 |
| **total** | | **1.151** | 100% | |

**opt (opt, adapter + full), n=4: wall 1.194 ms per call** (instrumented ELF; 1400 timed calls; native window 1.186 ms, outside 8.2 us)

| stage | phase | latency ms | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| Go: buffers + random scalars + entry/exit (outside native window) | serial | 0.0082 | 0.7% | - |
| context init + plan + goroutine launch (ph0) | serial | 0.0053 | 0.4% | - |
| decompression (G2 signatures) | parallel | 0.0625 | 5.2% | 0.2309 |
| subgroup check (G2 signatures; G1 keys: 0 by design) | parallel | 0.0618 | 5.2% | 0.2286 |
| hash-to-curve (G2) | parallel | 0.2275 | 19.0% | 0.8406 |
| hash-to-curve: batch normalization | parallel | 0.0083 | 0.7% | 0.0308 |
| scalar multiplication G2 (+ lane sum) | parallel | 0.0951 | 8.0% | 0.3514 |
| scalar multiplication G1 | parallel | 0.0573 | 4.8% | 0.2117 |
| scalar multiplication G1: batch normalization | parallel | 0.0064 | 0.5% | 0.0238 |
| Miller loops (range terms) | parallel | 0.2552 | 21.4% | 0.9431 |
| range glue (padding, copies, adds) | parallel | 0.0008 | 0.1% | 0.0029 |
| commits + merge tree + frees + channel sync (ph2) | serial | 0.0247 | 2.1% | 0.0179 |
| final verify: signature-term Miller loop | serial | 0.1367 | 11.4% | 0.1367 |
| final verify: GT combine + final exponentiation | serial | 0.2393 | 20.0% | 0.2393 |
| final verify: glue (to-affine, conj.) | serial | 0.0052 | 0.4% | 0.0052 |
| **total** | | **1.194** | 100% | |

**opt (opt, adapter + full), n=6: wall 1.505 ms per call** (instrumented ELF; 1050 timed calls; native window 1.497 ms, outside 7.7 us)

| stage | phase | latency ms | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| Go: buffers + random scalars + entry/exit (outside native window) | serial | 0.0077 | 0.5% | - |
| context init + plan + goroutine launch (ph0) | serial | 0.0049 | 0.3% | - |
| decompression (G2 signatures) | parallel | 0.0873 | 5.8% | 0.2127 |
| subgroup check (G2 signatures; G1 keys: 0 by design) | parallel | 0.0797 | 5.3% | 0.1943 |
| hash-to-curve (G2) | parallel | 0.2967 | 19.7% | 0.7228 |
| hash-to-curve: batch normalization | parallel | 0.0105 | 0.7% | 0.0256 |
| scalar multiplication G2 (+ lane sum) | parallel | 0.1234 | 8.2% | 0.3007 |
| scalar multiplication G1 | parallel | 0.0816 | 5.4% | 0.1988 |
| scalar multiplication G1: batch normalization | parallel | 0.0072 | 0.5% | 0.0176 |
| Miller loops (range terms) | parallel | 0.4084 | 27.1% | 0.9947 |
| range glue (padding, copies, adds) | parallel | 0.0011 | 0.1% | 0.0026 |
| commits + merge tree + frees + channel sync (ph2) | serial | 0.0176 | 1.2% | 0.0102 |
| final verify: signature-term Miller loop | serial | 0.1348 | 9.0% | 0.1348 |
| final verify: GT combine + final exponentiation | serial | 0.2387 | 15.9% | 0.2387 |
| final verify: glue (to-affine, conj.) | serial | 0.0047 | 0.3% | 0.0047 |
| **total** | | **1.505** | 100% | |

**opt (opt, adapter + full), n=8: wall 1.508 ms per call** (instrumented ELF; 875 timed calls; native window 1.497 ms, outside 10.9 us)

| stage | phase | latency ms | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| Go: buffer construction (copy sigs, pks) [pprof] | serial | 0.0006 | 0.0% | - |
| Go: random scalar generation [pprof] | serial | 0.0103 | 0.7% | - |
| Go: entry/exit, pools, allocation, last free (remainder) | serial | 0.0000 | 0.0% | - |
| context init + plan + goroutine launch (ph0) | serial | 0.0052 | 0.3% | - |
| decompression (G2 signatures) | parallel | 0.0793 | 5.3% | 0.2999 |
| subgroup check (G2 signatures; G1 keys: 0 by design) | parallel | 0.0801 | 5.3% | 0.3030 |
| hash-to-curve (G2) | parallel | 0.2828 | 18.8% | 1.0691 |
| hash-to-curve: batch normalization | parallel | 0.0100 | 0.7% | 0.0376 |
| scalar multiplication G2 (+ lane sum) | parallel | 0.1272 | 8.4% | 0.4810 |
| scalar multiplication G1 | parallel | 0.0748 | 5.0% | 0.2827 |
| scalar multiplication G1: batch normalization | parallel | 0.0070 | 0.5% | 0.0265 |
| Miller loops (range terms) | parallel | 0.4229 | 28.0% | 1.5989 |
| range glue (padding, copies, adds) | parallel | 0.0009 | 0.1% | 0.0033 |
| commits + merge tree + frees + channel sync (ph2) | serial | 0.0257 | 1.7% | 0.0197 |
| final verify: signature-term Miller loop | serial | 0.1363 | 9.0% | 0.1363 |
| final verify: GT combine + final exponentiation | serial | 0.2394 | 15.9% | 0.2394 |
| final verify: glue (to-affine, conj.) | serial | 0.0055 | 0.4% | 0.0055 |
| **total** | | **1.508** | 100% | |

**opt (opt, adapter + full), n=16: wall 2.221 ms per call** (instrumented ELF; 700 timed calls; native window 2.203 ms, outside 17.9 us)

| stage | phase | latency ms | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| Go: buffers + random scalars + entry/exit (outside native window) | serial | 0.0179 | 0.8% | - |
| context init + plan + goroutine launch (ph0) | serial | 0.0052 | 0.2% | - |
| decompression (G2 signatures) | parallel | 0.0846 | 3.8% | 0.3231 |
| subgroup check (G2 signatures; G1 keys: 0 by design) | parallel | 0.1267 | 5.7% | 0.4838 |
| hash-to-curve (G2) | parallel | 0.4846 | 21.8% | 1.8502 |
| hash-to-curve: batch normalization | parallel | 0.0129 | 0.6% | 0.0491 |
| scalar multiplication G2 (+ lane sum) | parallel | 0.2120 | 9.5% | 0.8095 |
| scalar multiplication G1 | parallel | 0.1067 | 4.8% | 0.4075 |
| scalar multiplication G1: batch normalization | parallel | 0.0082 | 0.4% | 0.0314 |
| Miller loops (range terms) | parallel | 0.7537 | 33.9% | 2.8775 |
| range glue (padding, copies, adds) | parallel | 0.0009 | 0.0% | 0.0033 |
| commits + merge tree + frees + channel sync (ph2) | serial | 0.0262 | 1.2% | 0.0193 |
| final verify: signature-term Miller loop | serial | 0.1361 | 6.1% | 0.1361 |
| final verify: GT combine + final exponentiation | serial | 0.2396 | 10.8% | 0.2396 |
| final verify: glue (to-affine, conj.) | serial | 0.0055 | 0.2% | 0.0055 |
| **total** | | **2.221** | 100% | |

**opt (opt, adapter + full), n=32: wall 3.476 ms per call** (instrumented ELF; 350 timed calls; native window 3.446 ms, outside 30.8 us)

| stage | phase | latency ms | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| Go: buffer construction (copy sigs, pks) [pprof] | serial | 0.0000 | 0.0% | - |
| Go: random scalar generation [pprof] | serial | 0.0250 | 0.7% | - |
| Go: entry/exit, pools, allocation, last free (remainder) | serial | 0.0058 | 0.2% | - |
| context init + plan + goroutine launch (ph0) | serial | 0.0055 | 0.2% | - |
| decompression (G2 signatures) | parallel | 0.1316 | 3.8% | 0.5135 |
| subgroup check (G2 signatures; G1 keys: 0 by design) | parallel | 0.2295 | 6.6% | 0.8959 |
| hash-to-curve (G2) | parallel | 0.8302 | 23.9% | 3.2403 |
| hash-to-curve: batch normalization | parallel | 0.0185 | 0.5% | 0.0721 |
| scalar multiplication G2 (+ lane sum) | parallel | 0.3713 | 10.7% | 1.4493 |
| scalar multiplication G1 | parallel | 0.1351 | 3.9% | 0.5272 |
| scalar multiplication G1: batch normalization | parallel | 0.0102 | 0.3% | 0.0400 |
| Miller loops (range terms) | parallel | 1.3053 | 37.5% | 5.0947 |
| range glue (padding, copies, adds) | parallel | 0.0008 | 0.0% | 0.0030 |
| commits + merge tree + frees + channel sync (ph2) | serial | 0.0262 | 0.8% | 0.0194 |
| final verify: signature-term Miller loop | serial | 0.1363 | 3.9% | 0.1363 |
| final verify: GT combine + final exponentiation | serial | 0.2397 | 6.9% | 0.2397 |
| final verify: glue (to-affine, conj.) | serial | 0.0055 | 0.2% | 0.0055 |
| **total** | | **3.476** | 100% | |

**opt (opt, adapter + full), n=128: wall 11.615 ms per call** (instrumented ELF; 140 timed calls; native window 11.505 ms, outside 109.3 us)

| stage | phase | latency ms | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| Go: buffers + random scalars + entry/exit (outside native window) | serial | 0.1093 | 0.9% | - |
| context init + plan + goroutine launch (ph0) | serial | 0.0056 | 0.0% | - |
| decompression (G2 signatures) | parallel | 0.5618 | 4.8% | 2.1762 |
| subgroup check (G2 signatures; G1 keys: 0 by design) | parallel | 0.9125 | 7.9% | 3.5344 |
| hash-to-curve (G2) | parallel | 3.3341 | 28.7% | 12.9146 |
| hash-to-curve: batch normalization | parallel | 0.0540 | 0.5% | 0.2093 |
| scalar multiplication G2 (+ lane sum) | parallel | 1.4882 | 12.8% | 5.7648 |
| scalar multiplication G1 | parallel | 0.5560 | 4.8% | 2.1537 |
| scalar multiplication G1: batch normalization | parallel | 0.0234 | 0.2% | 0.0908 |
| Miller loops (range terms) | parallel | 4.1410 | 35.7% | 16.0405 |
| range glue (padding, copies, adds) | parallel | 0.0147 | 0.1% | 0.0571 |
| commits + merge tree + frees + channel sync (ph2) | serial | 0.0292 | 0.3% | 0.0203 |
| final verify: signature-term Miller loop | serial | 0.1379 | 1.2% | 0.1379 |
| final verify: GT combine + final exponentiation | serial | 0.2412 | 2.1% | 0.2412 |
| final verify: glue (to-affine, conj.) | serial | 0.0056 | 0.0% | 0.0056 |
| **total** | | **11.615** | 100% | |

**opt (opt, adapter + full), n=1000: wall 85.876 ms per call** (instrumented ELF; 21 timed calls; native window 85.074 ms, outside 801.9 us)

| stage | phase | latency ms | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| Go: buffer construction (copy sigs, pks) [pprof] | serial | 0.0000 | 0.0% | - |
| Go: random scalar generation [pprof] | serial | 0.7554 | 0.9% | - |
| Go: entry/exit, pools, allocation, last free (remainder) | serial | 0.0465 | 0.1% | - |
| context init + plan + goroutine launch (ph0) | serial | 0.0082 | 0.0% | - |
| decompression (G2 signatures) | parallel | 4.5438 | 5.3% | 17.5509 |
| subgroup check (G2 signatures; G1 keys: 0 by design) | parallel | 7.0456 | 8.2% | 27.2142 |
| hash-to-curve (G2) | parallel | 25.9184 | 30.2% | 100.1123 |
| hash-to-curve: batch normalization | parallel | 0.4008 | 0.5% | 1.5483 |
| scalar multiplication G2 (+ lane sum) | parallel | 11.5550 | 13.5% | 44.6322 |
| scalar multiplication G1 | parallel | 4.5212 | 5.3% | 17.4635 |
| scalar multiplication G1: batch normalization | parallel | 0.1618 | 0.2% | 0.6249 |
| Miller loops (range terms) | parallel | 30.3367 | 35.3% | 117.1785 |
| GT accumulation | parallel | 0.0126 | 0.0% | 0.0486 |
| range glue (padding, copies, adds) | parallel | 0.1432 | 0.2% | 0.5529 |
| commits + merge tree + frees + channel sync (ph2) | serial | 0.0342 | 0.0% | 0.0188 |
| final verify: signature-term Miller loop | serial | 0.1412 | 0.2% | 0.1412 |
| final verify: GT combine + final exponentiation | serial | 0.2455 | 0.3% | 0.2455 |
| final verify: glue (to-affine, conj.) | serial | 0.0057 | 0.0% | 0.0057 |
| **total** | | **85.876** | 100% | |

**Prysm/blst backend, n=1: wall 1.471 ms per call** (instrumented ELF; 875 timed calls)

| stage | phase | latency ms (estimate) | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| decompression (Go BatchUncompress -> blst_p2_uncompress) | parallel* | 0.0365 | 2.5% | 0.0362 |
| per-item aggregate: G2 subgroup + hash-to-curve + 2 scalar mults + buffered Miller loops | parallel* | 0.4186 | 28.5% | 0.4161 |
| commit (Miller loops of still-buffered pairs) | parallel* | 0.3002 | 20.4% | 0.2984 |
| context merge | parallel* | 0.0000 | 0.0% | 0.0000 |
| context init | parallel* | 0.0000 | 0.0% | 0.0000 |
| Go: random scalar generation (mutex-protected, per item) [pprof] | parallel* | 0.0068 | 0.5% | 0.0067 |
| Go: scheduler (create/park/wake, Gosched, channels) [pprof] | parallel* | 0.0000 | 0.0% | 0.0000 |
| Go: allocation + GC + binding glue [pprof] | parallel* | 0.0055 | 0.4% | 0.0055 |
| final verify: signature-term Miller + final exponentiation (BLST) | serial | 0.7030 | 47.8% | 0.7030 |
| **total** | | **1.471** | 100% | |

**Prysm/blst backend, n=3: wall 2.087 ms per call** (instrumented ELF; 875 timed calls)

| stage | phase | latency ms (estimate) | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| decompression (Go BatchUncompress -> blst_p2_uncompress) | parallel* | 0.0516 | 2.5% | 0.1237 |
| per-item aggregate: G2 subgroup + hash-to-curve + 2 scalar mults + buffered Miller loops | parallel* | 0.7713 | 37.0% | 1.8505 |
| commit (Miller loops of still-buffered pairs) | parallel* | 0.5555 | 26.6% | 1.3327 |
| context merge | parallel* | 0.0055 | 0.3% | 0.0133 |
| context init | parallel* | 0.0000 | 0.0% | 0.0001 |
| final verify: signature-term Miller + final exponentiation (BLST) | serial | 0.7032 | 33.7% | 0.7032 |
| **total** | | **2.087** | 100% | |

**Prysm/blst backend, n=4: wall 2.214 ms per call** (instrumented ELF; 875 timed calls)

| stage | phase | latency ms (estimate) | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| decompression (Go BatchUncompress -> blst_p2_uncompress) | parallel* | 0.0672 | 3.0% | 0.1782 |
| per-item aggregate: G2 subgroup + hash-to-curve + 2 scalar mults + buffered Miller loops | parallel* | 0.8602 | 38.8% | 2.2819 |
| commit (Miller loops of still-buffered pairs) | parallel* | 0.5796 | 26.2% | 1.5376 |
| context merge | parallel* | 0.0035 | 0.2% | 0.0094 |
| context init | parallel* | 0.0000 | 0.0% | 0.0001 |
| final verify: signature-term Miller + final exponentiation (BLST) | serial | 0.7036 | 31.8% | 0.7036 |
| **total** | | **2.214** | 100% | |

**Prysm/blst backend, n=6: wall 3.213 ms per call** (instrumented ELF; 525 timed calls)

| stage | phase | latency ms (estimate) | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| decompression (Go BatchUncompress -> blst_p2_uncompress) | parallel* | 0.1091 | 3.4% | 0.2710 |
| per-item aggregate: G2 subgroup + hash-to-curve + 2 scalar mults + buffered Miller loops | parallel* | 1.4974 | 46.6% | 3.7179 |
| commit (Miller loops of still-buffered pairs) | parallel* | 0.8950 | 27.9% | 2.2222 |
| context merge | parallel* | 0.0053 | 0.2% | 0.0133 |
| context init | parallel* | 0.0000 | 0.0% | 0.0001 |
| final verify: signature-term Miller + final exponentiation (BLST) | serial | 0.7064 | 22.0% | 0.7064 |
| **total** | | **3.213** | 100% | |

**Prysm/blst backend, n=8: wall 3.549 ms per call** (instrumented ELF; 525 timed calls)

| stage | phase | latency ms (estimate) | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| decompression (Go BatchUncompress -> blst_p2_uncompress) | parallel* | 0.1348 | 3.8% | 0.3624 |
| per-item aggregate: G2 subgroup + hash-to-curve + 2 scalar mults + buffered Miller loops | parallel* | 1.6997 | 47.9% | 4.5682 |
| commit (Miller loops of still-buffered pairs) | parallel* | 0.9755 | 27.5% | 2.6219 |
| context merge | parallel* | 0.0036 | 0.1% | 0.0096 |
| context init | parallel* | 0.0000 | 0.0% | 0.0001 |
| Go: random scalar generation (mutex-protected, per item) [pprof] | parallel* | 0.0165 | 0.5% | 0.0444 |
| Go: scheduler (create/park/wake, Gosched, channels) [pprof] | parallel* | 0.0072 | 0.2% | 0.0192 |
| Go: allocation + GC + binding glue [pprof] | parallel* | 0.0083 | 0.2% | 0.0222 |
| final verify: signature-term Miller + final exponentiation (BLST) | serial | 0.7035 | 19.8% | 0.7035 |
| **total** | | **3.549** | 100% | |

**Prysm/blst backend, n=16: wall 6.125 ms per call** (instrumented ELF; 280 timed calls)

| stage | phase | latency ms (estimate) | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| decompression (Go BatchUncompress -> blst_p2_uncompress) | parallel* | 0.2753 | 4.5% | 0.7469 |
| per-item aggregate: G2 subgroup + hash-to-curve + 2 scalar mults + buffered Miller loops | parallel* | 3.4739 | 56.7% | 9.4242 |
| commit (Miller loops of still-buffered pairs) | parallel* | 1.6686 | 27.2% | 4.5268 |
| context merge | parallel* | 0.0045 | 0.1% | 0.0122 |
| context init | parallel* | 0.0000 | 0.0% | 0.0001 |
| final verify: signature-term Miller + final exponentiation (BLST) | serial | 0.7022 | 11.5% | 0.7022 |
| **total** | | **6.125** | 100% | |

**Prysm/blst backend, n=32: wall 11.535 ms per call** (instrumented ELF; 175 timed calls)

| stage | phase | latency ms (estimate) | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| decompression (Go BatchUncompress -> blst_p2_uncompress) | parallel* | 0.5536 | 4.8% | 1.4992 |
| per-item aggregate: G2 subgroup + hash-to-curve + 2 scalar mults + buffered Miller loops | parallel* | 10.1288 | 87.8% | 27.4310 |
| commit (Miller loops of still-buffered pairs) | parallel* | 0.0416 | 0.4% | 0.1126 |
| context merge | parallel* | 0.0037 | 0.0% | 0.0099 |
| context init | parallel* | 0.0000 | 0.0% | 0.0001 |
| Go: random scalar generation (mutex-protected, per item) [pprof] | parallel* | 0.0746 | 0.6% | 0.2019 |
| Go: scheduler (create/park/wake, Gosched, channels) [pprof] | parallel* | 0.0107 | 0.1% | 0.0288 |
| Go: allocation + GC + binding glue [pprof] | parallel* | 0.0195 | 0.2% | 0.0529 |
| final verify: signature-term Miller + final exponentiation (BLST) | serial | 0.7030 | 6.1% | 0.7030 |
| **total** | | **11.535** | 100% | |

**Prysm/blst backend, n=128: wall 41.128 ms per call** (instrumented ELF; 42 timed calls)

| stage | phase | latency ms (estimate) | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| decompression (Go BatchUncompress -> blst_p2_uncompress) | parallel* | 2.0490 | 5.0% | 6.0214 |
| per-item aggregate: G2 subgroup + hash-to-curve + 2 scalar mults + buffered Miller loops | parallel* | 37.4778 | 91.1% | 110.1364 |
| commit (Miller loops of still-buffered pairs) | parallel* | 0.8941 | 2.2% | 2.6275 |
| context merge | parallel* | 0.0043 | 0.0% | 0.0126 |
| context init | parallel* | 0.0000 | 0.0% | 0.0001 |
| final verify: signature-term Miller + final exponentiation (BLST) | serial | 0.7023 | 1.7% | 0.7023 |
| **total** | | **41.128** | 100% | |

**Prysm/blst backend, n=1000: wall 311.966 ms per call** (instrumented ELF; 11 timed calls)

| stage | phase | latency ms (estimate) | share of latency | CPU ms (all threads) |
|---|---|---:|---:|---:|
| decompression (Go BatchUncompress -> blst_p2_uncompress) | parallel* | 15.8286 | 5.1% | 47.2543 |
| per-item aggregate: G2 subgroup + hash-to-curve + 2 scalar mults + buffered Miller loops | parallel* | 292.6302 | 93.8% | 873.6102 |
| commit (Miller loops of still-buffered pairs) | parallel* | 1.0384 | 0.3% | 3.0999 |
| context merge | parallel* | 0.0040 | 0.0% | 0.0119 |
| context init | parallel* | 0.0000 | 0.0% | 0.0001 |
| Go: random scalar generation (mutex-protected, per item) [pprof] | parallel* | 1.4104 | 0.5% | 4.2105 |
| Go: scheduler (create/park/wake, Gosched, channels) [pprof] | parallel* | 0.1322 | 0.0% | 0.3947 |
| Go: allocation + GC + binding glue [pprof] | parallel* | 0.2204 | 0.1% | 0.6579 |
| final verify: signature-term Miller + final exponentiation (BLST) | serial | 0.7022 | 0.2% | 0.7022 |
| **total** | | **311.966** | 100% | |

#### Run conditions (all timed invocations in raw/runs.jsonl)

| phase | invocations | rc | no_turbo | load at start (max) | idle wait s (max) | idle timeouts | runs with a foreign heavy process in a .cond snapshot | MHz samples during runs (min-median-max) | first start - last end |
|---|---:|---|---|---:|---:|---:|---:|---|---|
| envarms | 22 | [0] | ['0'] | 0.49 | 210 | 0 | 0 | 400-3201-3400 | 2026-11-14T00:28 - 2026-11-15T21:42 |
| wraparms | 18 | [0] | ['0'] | 0.47 | 180 | 0 | 0 | 400-3400-3406 | 2026-11-14T01:10 - 2026-11-15T22:23 |
| stages | 54 | [0] | ['0'] | 0.49 | 120 | 0 | 0 | 3400-3400-3400 | 2026-11-14T01:40 - 2026-11-15T23:15 |
| pprof | 30 | [0] | ['0'] | 0.43 | 120 | 0 | 0 | 3146-3400-3400 | 2026-11-14T01:44 - 2026-11-15T21:01 |
| cgo | 2 | [0] | ['0'] | 0.39 | 30 | 0 | 0 | 3400-3400-3400 | 2026-11-14T02:03 - 2026-11-15T21:02 |
| pbc | 6 | [0] | ['0'] | 0.46 | 30 | 0 | 0 | - | 2026-11-14T02:03 - 2026-11-15T21:04 |
| final | 6 | [0] | ['0'] | 0.43 | 120 | 0 | 0 | 2454-3400-3400 | 2026-11-14T02:06 - 2026-11-15T21:11 |
| wrapfinal | 12 | [0] | ['0'] | 0.44 | 120 | 0 | 0 | 3154-3400-3400 | 2026-11-14T02:15 - 2026-11-15T21:28 |
| envarms-noturbo | 8 | [0] | ['1'] | 0.47 | 180 | 0 | 0 | 916-1200-1202 | 2026-11-14T02:49 - 2026-11-15T22:02 |
| pbc-noturbo | 6 | [0] | ['1'] | 0.49 | 120 | 0 | 0 | - | 2026-11-14T03:08 - 2026-11-15T22:11 |
| cap | 12 | [0] | ['0'] | 0.48 | 90 | 0 | 0 | 3108-3311-3400 | 2026-11-14T03:28 - 2026-11-15T22:40 |
| envarms-g1 | 8 | [0] | ['0'] | 0.42 | 90 | 0 | 0 | 400-3400-3410 | 2026-11-14T03:45 - 2026-11-15T22:56 |
| wraparms-g1 | 8 | [0] | ['0'] | 0.36 | 60 | 0 | 0 | 400-3400-3401 | 2026-11-14T04:00 - 2026-11-15T23:11 |
| wraparms-noturbo | 8 | [0] | ['1'] | 0.49 | 120 | 0 | 0 | 787-1200-1203 | 2026-11-14T04:17 - 2026-11-15T23:32 |
| capq | 14 | [0] | ['0'] | 0.49 | 120 | 0 | 0 | 3400-3400-3400 | 2026-11-14T04:36 - 2026-11-15T23:38 |
| capx | 14 | [0] | ['0'] | 0.47 | 120 | 0 | 0 | 2700-3200-3400 | 2026-11-14T04:38 - 2026-11-16T00:07 |

