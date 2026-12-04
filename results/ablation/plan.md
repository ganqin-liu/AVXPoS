# VMS range plans at GOMAXPROCS=4 (model of bridge.go + vms8 route)

frontend = item count per native frontend call (5-7 run on padded 8-lane kernels, 3 on 4-lane);
miller = r52_miller_scheduled groups per 64-item chunk (N = narrow single-instance loop, Wk = k-lane);
cgo = native calls per VMS call (single: 4; multi: 5R+4); merges = BLST context merges.

## default

| n | path | ranges | range sizes | frontend calls by width | Miller groups | cgo | merges |
|---:|---|---:|---|---|---|---:|---:|
| 1 | single-ctx | 1 | {1: 1} | {1: 1} | {'N1': 1} | 4 | 0 |
| 3 | multi | 3 | {1: 3} | {1: 3} | {'N1': 3} | 19 | 3 |
| 4 | multi | 4 | {1: 4} | {1: 4} | {'N1': 4} | 24 | 4 |
| 6 | multi | 3 | {2: 3} | {2: 3} | {'N2': 3} | 19 | 3 |
| 8 | multi | 4 | {2: 4} | {2: 4} | {'N2': 4} | 24 | 4 |
| 16 | multi | 4 | {4: 4} | {4: 4} | {'W4(4)': 4} | 24 | 4 |
| 32 | multi | 4 | {8: 4} | {8: 4} | {'W4(8)': 4} | 24 | 4 |
| 128 | multi | 4 | {32: 4} | {8: 16} | {'W8(32)': 4} | 24 | 4 |
| 1000 | multi | 4 | {232: 1, 256: 3} | {8: 125} | {'W8(64)': 15, 'W8(40)': 1} | 24 | 4 |

## Z32 (PRYSM_AVX_BATCH_WORKERS=32)

| n | path | ranges | range sizes | frontend calls by width | Miller groups | cgo | merges |
|---:|---|---:|---|---|---|---:|---:|
| 1 | single-ctx | 1 | {1: 1} | {1: 1} | {'N1': 1} | 4 | 0 |
| 3 | multi | 3 | {1: 3} | {1: 3} | {'N1': 3} | 19 | 3 |
| 4 | multi | 4 | {1: 4} | {1: 4} | {'N1': 4} | 24 | 4 |
| 6 | multi | 6 | {1: 6} | {1: 6} | {'N1': 6} | 34 | 6 |
| 8 | multi | 8 | {1: 8} | {1: 8} | {'N1': 8} | 44 | 8 |
| 16 | multi | 16 | {1: 16} | {1: 16} | {'N1': 16} | 84 | 16 |
| 32 | multi | 32 | {1: 32} | {1: 32} | {'N1': 32} | 164 | 32 |
| 128 | multi | 32 | {4: 32} | {4: 32} | {'W4(4)': 32} | 164 | 32 |
| 1000 | multi | 32 | {8: 1, 32: 31} | {8: 125} | {'W8(32)': 31, 'W4(8)': 1} | 164 | 32 |

## W1 (PRYSM_AVX_BATCH_WORKERS=1048576)

| n | path | ranges | range sizes | frontend calls by width | Miller groups | cgo | merges |
|---:|---|---:|---|---|---|---:|---:|
| 1 | single-ctx | 1 | {1: 1} | {1: 1} | {'N1': 1} | 4 | 0 |
| 3 | multi | 3 | {1: 3} | {1: 3} | {'N1': 3} | 19 | 3 |
| 4 | multi | 4 | {1: 4} | {1: 4} | {'N1': 4} | 24 | 4 |
| 6 | multi | 6 | {1: 6} | {1: 6} | {'N1': 6} | 34 | 6 |
| 8 | multi | 8 | {1: 8} | {1: 8} | {'N1': 8} | 44 | 8 |
| 16 | multi | 16 | {1: 16} | {1: 16} | {'N1': 16} | 84 | 16 |
| 32 | multi | 32 | {1: 32} | {1: 32} | {'N1': 32} | 164 | 32 |
| 128 | multi | 128 | {1: 128} | {1: 128} | {'N1': 128} | 644 | 128 |
| 1000 | multi | 1000 | {1: 1000} | {1: 1000} | {'N1': 1000} | 5004 | 1000 |

## auto (PRYSM_AVX_BATCH_WORKERS=auto)

| n | path | ranges | range sizes | frontend calls by width | Miller groups | cgo | merges |
|---:|---|---:|---|---|---|---:|---:|
| 1 | single-ctx | 1 | {1: 1} | {1: 1} | {'N1': 1} | 4 | 0 |
| 3 | multi | 2 | {1: 1, 2: 1} | {1: 1, 2: 1} | {'N2': 1, 'N1': 1} | 14 | 2 |
| 4 | multi | 2 | {2: 2} | {2: 2} | {'N2': 2} | 14 | 2 |
| 6 | multi | 3 | {2: 3} | {2: 3} | {'N2': 3} | 19 | 3 |
| 8 | multi | 4 | {2: 4} | {2: 4} | {'N2': 4} | 24 | 4 |
| 16 | multi | 4 | {4: 4} | {4: 4} | {'W4(4)': 4} | 24 | 4 |
| 32 | multi | 4 | {8: 4} | {8: 4} | {'W4(8)': 4} | 24 | 4 |
| 128 | multi | 4 | {32: 4} | {8: 16} | {'W8(32)': 4} | 24 | 4 |
| 1000 | multi | 4 | {232: 1, 256: 3} | {8: 125} | {'W8(64)': 15, 'W8(40)': 1} | 24 | 4 |

## single (PRYSM_AVX_BATCH_WORKERS=1)

| n | path | ranges | range sizes | frontend calls by width | Miller groups | cgo | merges |
|---:|---|---:|---|---|---|---:|---:|
| 1 | single-ctx | 1 | {1: 1} | {1: 1} | {'N1': 1} | 4 | 0 |
| 3 | single-ctx | 1 | {3: 1} | {3: 1} | {'N3': 1} | 4 | 0 |
| 4 | single-ctx | 1 | {4: 1} | {4: 1} | {'W4(4)': 1} | 4 | 0 |
| 6 | single-ctx | 1 | {6: 1} | {6: 1} | {'W2(6)': 1} | 4 | 0 |
| 8 | single-ctx | 1 | {8: 1} | {8: 1} | {'W4(8)': 1} | 4 | 0 |
| 16 | single-ctx | 1 | {16: 1} | {8: 2} | {'W8(16)': 1} | 4 | 0 |
| 32 | single-ctx | 1 | {32: 1} | {8: 4} | {'W8(32)': 1} | 4 | 0 |
| 128 | single-ctx | 1 | {128: 1} | {8: 16} | {'W8(64)': 2} | 4 | 0 |
| 1000 | single-ctx | 1 | {1000: 1} | {8: 125} | {'W8(64)': 15, 'W8(40)': 1} | 4 | 0 |

