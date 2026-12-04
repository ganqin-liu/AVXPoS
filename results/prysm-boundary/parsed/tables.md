## C-level API (cycles per verified item, turbo off, CPU 1; median of rounds)

| op | n | Scalar C (blst) | Liu et al. | submitted AVXPoS | opt | opt speedup vs scalar | opt vs submitted | blst in opt binary | paper scalar / Liu / AVXPoS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| single verify | 1 | 4119114 | 2429685 | 2335177 | 1886991 | 2.18x | 1.24x | 4129855 | 4131062/2437399/2361518 |
| aggregation | 1 | – | – | – | 1259126 | 2.01x | – | 2532102 | – |
| aggregation | 2 | 2365388 | 1559453 | 1260898 | 900197 | 2.63x | 1.40x | 2365700 | 2392586/1571572/1272421 |
| aggregation | 3 | 2309562 | 1531877 | 1226332 | 895079 | 2.58x | 1.37x | 2308521 | 2322413/1541623/1234237 |
| aggregation | 4 | 2279112 | 1517871 | 969349 | 733480 | 3.11x | 1.32x | 2281913 | 2284104/1526168/972891 |
| aggregation | 5 | 2261425 | 1509490 | 1144922 | 831282 | 2.72x | 1.38x | 2265888 | 2271267/1517774/1150768 |
| aggregation | 6 | 2253917 | 1502103 | 1032712 | 741918 | 3.04x | 1.39x | 2252019 | 2258109/1510886/1036650 |
| aggregation | 7 | 2246572 | 1498396 | 933442 | 728786 | 3.08x | 1.28x | 2243756 | 2255190/1508229/938392 |
| aggregation | 8 | 2245049 | 1497204 | 821107 | 640440 | 3.51x | 1.28x | 2239963 | 2238449/1533564/820697 |

## Main paths, turbo ON (RealVerifyPath_BackendCompare, 5 x 3 s)

| benchmark | blst ms | opt ms | blst/opt | reps | paper blst/avx |
|---|---:|---:|---:|---|---|
| RealVerifyPath_BackendCompare/FAV/n=512 | 1.310 | 0.699 | 1.87x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=50 | 17.000 | 6.202 | 2.74x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=100 | 32.283 | 11.409 | 2.83x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=150 | 47.840 | 14.211 | 3.37x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=200 | 63.963 | 19.289 | 3.32x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=250 | 79.181 | 22.265 | 3.56x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=300 | 94.468 | 28.847 | 3.27x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=350 | 110.434 | 33.625 | 3.28x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=400 | 125.627 | 37.757 | 3.33x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=450 | 141.129 | 42.305 | 3.34x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=500 | 156.752 | 46.697 | 3.36x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=550 | 172.161 | 51.174 | 3.36x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=600 | 187.592 | 55.764 | 3.36x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=650 | 203.352 | 60.188 | 3.38x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=700 | 218.774 | 64.499 | 3.39x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=750 | 234.138 | 68.746 | 3.41x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=800 | 249.809 | 73.318 | 3.41x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=850 | 265.368 | 78.022 | 3.40x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=900 | 280.878 | 81.958 | 3.43x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=950 | 296.196 | 86.192 | 3.44x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=1000 | 312.162 | 90.017 | 3.47x | 5/5 | – |
| RealVerifyPath_BackendCompare/Verify/n=1 | 1.103 | 0.593 | 1.86x | 5/5 | – |

## Small VMS batches, turbo ON (5 x 3 s)

| benchmark | blst ms | opt ms | blst/opt | reps | paper blst/avx |
|---|---:|---:|---:|---|---|
| VerifyMultipleSignatures_SmallBatches/n=1 | 1.470 | 0.779 | 1.89x | 5/5 | 1.649/1.078 |
| VerifyMultipleSignatures_SmallBatches/n=2 | 1.674 | 0.954 | 1.75x | 5/5 | 1.861/1.315 |
| VerifyMultipleSignatures_SmallBatches/n=3 | 2.088 | 1.148 | 1.82x | 5/5 | 2.327/1.615 |
| VerifyMultipleSignatures_SmallBatches/n=4 | 2.214 | 1.193 | 1.86x | 5/5 | 2.447/1.676 |
| VerifyMultipleSignatures_SmallBatches/n=6 | 3.219 | 1.502 | 2.14x | 5/5 | 3.547/1.776 |
| VerifyMultipleSignatures_SmallBatches/n=8 | 3.548 | 1.505 | 2.36x | 5/5 | 3.868/1.844 |
| VerifyMultipleSignatures_SmallBatches/n=12 | 4.909 | 2.222 | 2.21x | 5/5 | 5.325/2.502 |
| VerifyMultipleSignatures_SmallBatches/n=16 | 6.117 | 2.221 | 2.75x | 5/5 | 6.699/2.587 |
| VerifyMultipleSignatures_SmallBatches/n=24 | 9.678 | 3.401 | 2.85x | 5/5 | 10.400/4.003 |
| VerifyMultipleSignatures_SmallBatches/n=32 | 11.526 | 3.479 | 3.31x | 5/5 | 12.443/4.285 |

## Main paths, turbo OFF

| benchmark | blst ms | opt ms | blst/opt | reps | paper blst/avx |
|---|---:|---:|---:|---|---|
| RealVerifyPath_BackendCompare/FAV/n=512 | 3.763 | 1.862 | 2.02x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=50 | 48.658 | 16.631 | 2.93x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=100 | 92.292 | 30.240 | 3.05x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=150 | 137.495 | 37.867 | 3.63x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=200 | 183.106 | 51.664 | 3.54x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=250 | 226.840 | 59.053 | 3.84x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=300 | 270.642 | 74.199 | 3.65x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=350 | 317.646 | 81.490 | 3.90x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=400 | 360.350 | 95.168 | 3.79x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=450 | 405.006 | 109.097 | 3.71x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=500 | 450.496 | 116.300 | 3.87x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=550 | 494.683 | 131.535 | 3.76x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=600 | 538.479 | 138.555 | 3.89x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=650 | 582.355 | 152.536 | 3.82x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=700 | 627.619 | 159.587 | 3.93x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=750 | 670.989 | 173.460 | 3.87x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=800 | 716.171 | 181.793 | 3.94x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=850 | 761.178 | 195.900 | 3.89x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=900 | 805.055 | 209.930 | 3.83x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=950 | 850.976 | 216.932 | 3.92x | 5/5 | – |
| RealVerifyPath_BackendCompare/MAV/n=1000 | 896.260 | 231.047 | 3.88x | 5/5 | – |
| RealVerifyPath_BackendCompare/Verify/n=1 | 2.815 | 1.603 | 1.76x | 5/5 | – |

## Small VMS batches, turbo OFF

| benchmark | blst ms | opt ms | blst/opt | reps | paper blst/avx |
|---|---:|---:|---:|---|---|
| VerifyMultipleSignatures_SmallBatches/n=1 | 4.227 | 2.115 | 2.00x | 5/5 | – |
| VerifyMultipleSignatures_SmallBatches/n=2 | 4.816 | 2.540 | 1.90x | 5/5 | – |
| VerifyMultipleSignatures_SmallBatches/n=3 | 5.956 | 3.072 | 1.94x | 5/5 | – |
| VerifyMultipleSignatures_SmallBatches/n=4 | 6.394 | 3.215 | 1.99x | 5/5 | – |
| VerifyMultipleSignatures_SmallBatches/n=6 | 9.207 | 3.992 | 2.31x | 5/5 | – |
| VerifyMultipleSignatures_SmallBatches/n=8 | 10.121 | 4.057 | 2.49x | 5/5 | – |
| VerifyMultipleSignatures_SmallBatches/n=12 | 14.027 | 5.887 | 2.38x | 5/5 | – |
| VerifyMultipleSignatures_SmallBatches/n=16 | 17.574 | 5.958 | 2.95x | 5/5 | – |
| VerifyMultipleSignatures_SmallBatches/n=24 | 27.488 | 9.124 | 3.01x | 5/5 | – |
| VerifyMultipleSignatures_SmallBatches/n=32 | 32.931 | 9.448 | 3.49x | 5/5 | – |

## Single worker (opt: PRYSM_AVX_BATCH_WORKERS=1, PRYSM_AVX_AFFINE_AGG_WORKERS=1), turbo ON

| benchmark | blst ms | opt ms | blst/opt | reps | paper blst/avx |
|---|---:|---:|---:|---|---|
| FastAggregateVerify_Scale50To500/n=50 | 1.016 | 0.611 | 1.66x | 5/5 | – |
| FastAggregateVerify_Scale50To500/n=100 | 1.110 | 0.619 | 1.79x | 5/5 | – |
| FastAggregateVerify_Scale50To500/n=150 | 1.134 | 0.631 | 1.80x | 5/5 | – |
| FastAggregateVerify_Scale50To500/n=200 | 1.159 | 0.638 | 1.82x | 5/5 | – |
| FastAggregateVerify_Scale50To500/n=250 | 1.180 | 0.645 | 1.83x | 5/5 | – |
| FastAggregateVerify_Scale50To500/n=300 | 1.205 | 0.655 | 1.84x | 5/5 | – |
| FastAggregateVerify_Scale50To500/n=350 | 1.229 | 0.662 | 1.86x | 5/5 | – |
| FastAggregateVerify_Scale50To500/n=400 | 1.251 | 0.668 | 1.87x | 5/5 | – |
| FastAggregateVerify_Scale50To500/n=450 | 1.273 | 0.678 | 1.88x | 5/5 | – |
| FastAggregateVerify_Scale50To500/n=500 | 1.299 | 0.688 | 1.89x | 5/5 | – |
| VerifyMultipleSignatures_Scale50To500/n=50 | 16.998 | 9.583 | 1.77x | 5/5 | – |
| VerifyMultipleSignatures_Scale50To500/n=100 | 32.293 | 18.540 | 1.74x | 5/5 | – |
| VerifyMultipleSignatures_Scale50To500/n=150 | 47.865 | 27.557 | 1.74x | 5/5 | – |
| VerifyMultipleSignatures_Scale50To500/n=200 | 63.974 | 36.228 | 1.77x | 5/5 | – |
| VerifyMultipleSignatures_Scale50To500/n=250 | 79.058 | 45.180 | 1.75x | 5/5 | – |
| VerifyMultipleSignatures_Scale50To500/n=300 | 94.398 | 54.245 | 1.74x | 5/5 | – |
| VerifyMultipleSignatures_Scale50To500/n=350 | 110.410 | 63.196 | 1.75x | 5/5 | – |
| VerifyMultipleSignatures_Scale50To500/n=400 | 125.591 | 71.963 | 1.75x | 5/5 | – |
| VerifyMultipleSignatures_Scale50To500/n=450 | 141.096 | 80.910 | 1.74x | 5/5 | – |
| VerifyMultipleSignatures_Scale50To500/n=500 | 156.738 | 89.781 | 1.75x | 5/5 | – |

## Invalid-batch failure path, turbo ON

| benchmark | blst ms | opt ms | blst/opt | reps | paper blst/avx |
|---|---:|---:|---:|---|---|
| SignatureBatchFailurePath/n=32/one-invalid-total | 46.647 | 24.696 | 1.89x | 5/5 | – |
| SignatureBatchFailurePath/n=32/valid-total | 11.525 | 3.482 | 3.31x | 5/5 | – |
| SignatureBatchFailurePath/n=32/one-invalid-initial | 11.523 | 3.482 | 3.31x | 5/5 | – |
| SignatureBatchFailurePath/n=128/valid-total | 41.116 | 11.624 | 3.54x | 5/5 | – |
| SignatureBatchFailurePath/n=128/one-invalid-total | 186.711 | 96.886 | 1.93x | 5/5 | – |
| SignatureBatchFailurePath/n=128/one-invalid-initial | 41.109 | 11.658 | 3.53x | 5/5 | – |
| SignatureBatchFailurePath/n=780/one-invalid-initial | 243.409 | 75.432 | 3.23x | 5/5 | – |
| SignatureBatchFailurePath/n=780/one-invalid-total | 1160.986 | 588.690 | 1.97x | 5/5 | – |
| SignatureBatchFailurePath/n=780/valid-total | 243.362 | 67.616 | 3.60x | 5/5 | – |

## FAV n=512 worker sensitivity, opt (PRYSM_AVX_AFFINE_AGG_WORKERS = w; 5 x 1 s, turbo ON)

| w | ms | reps |
|---:|---:|---:|
| 1 | 0.689 | 5 |
| 2 | 0.697 | 5 |
| 3 | 0.701 | 5 |
| 4 | 0.699 | 5 |
| 5 | 0.698 | 5 |
| 6 | 0.699 | 5 |
| 7 | 0.699 | 5 |
| 8 | 0.699 | 5 |
| 12 | 0.699 | 5 |
| 16 | 0.699 | 5 |
| 24 | 0.699 | 5 |
| 32 | 0.699 | 5 |

