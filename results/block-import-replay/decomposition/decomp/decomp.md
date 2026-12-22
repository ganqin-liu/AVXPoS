# Replay decomposition (ms per block)

## all blocks

| arm | blocks | import p50 | import mean | state transition p50 | mean | verification APIs mean | other BLS ops mean |
|---|---:|---:|---:|---:|---:|---:|---:|
| blst | 1280 | 110.9 | 161.8 | 59.0 | 86.2 | 6.45 | 29.19 |
| opt | 1280 | 99.5 | 148.0 | 47.7 | 72.6 | 3.50 | 17.96 |
| aux | 1280 | 108.6 | 158.0 | 57.1 | 83.4 | 3.50 | 29.02 |

blst - opt, means: import 13.81 = verification APIs 2.95 + other BLS ops 11.23 + remainder -0.37; state transition 13.59
aux - opt, means: import 10.03, state transition 10.76, verification APIs -0.01, other BLS ops 11.06; p50 import 9.02

Other BLS operations, mean ms per block by API: blst: aggregate_public_keys 28.91, signature_from_bytes 0.28; opt: aggregate_public_keys 17.76, signature_from_bytes 0.20; aux: aggregate_public_keys 28.74, signature_from_bytes 0.28

Calls per block: blst: aggregate_public_keys 5.0, signature_from_bytes 2.5; opt: aggregate_public_keys 5.0, signature_from_bytes 2.5; aux: aggregate_public_keys 5.0, signature_from_bytes 2.5

## non_epoch blocks

| arm | blocks | import p50 | import mean | state transition p50 | mean | verification APIs mean | other BLS ops mean |
|---|---:|---:|---:|---:|---:|---:|---:|
| blst | 1240 | 110.2 | 135.9 | 58.8 | 77.3 | 6.49 | 29.34 |
| opt | 1240 | 99.0 | 121.5 | 47.5 | 63.6 | 3.52 | 18.06 |
| aux | 1240 | 107.9 | 131.9 | 57.0 | 74.5 | 3.51 | 29.17 |

blst - opt, means: import 14.43 = verification APIs 2.97 + other BLS ops 11.28 + remainder 0.18; state transition 13.70
aux - opt, means: import 10.38, state transition 10.88, verification APIs -0.00, other BLS ops 11.11; p50 import 8.93

Other BLS operations, mean ms per block by API: blst: aggregate_public_keys 29.06, signature_from_bytes 0.29; opt: aggregate_public_keys 17.86, signature_from_bytes 0.20; aux: aggregate_public_keys 28.88, signature_from_bytes 0.28

Calls per block: blst: aggregate_public_keys 5.0, signature_from_bytes 2.5; opt: aggregate_public_keys 5.0, signature_from_bytes 2.5; aux: aggregate_public_keys 5.0, signature_from_bytes 2.5

## per run

| run | import p50 | state transition p50 | verification APIs mean | other BLS ops mean |
|---|---:|---:|---:|---:|
| blst-a | 110.0 | 58.8 | 6.36 | 28.78 |
| opt-a | 98.2 | 47.2 | 3.49 | 17.83 |
| aux-a | 108.9 | 57.1 | 3.49 | 28.72 |
| aux-b | 108.4 | 57.1 | 3.50 | 29.32 |
| opt-b | 100.3 | 48.4 | 3.51 | 18.08 |
| blst-b | 111.9 | 59.3 | 6.55 | 29.60 |
