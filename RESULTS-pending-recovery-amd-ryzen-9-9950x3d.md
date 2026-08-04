# Default-subnet transient recovery

Five one-shot mainnet episodes used Prysm's default subnet subscriptions and
the AVXPoS backend on the AMD Ryzen 9 9950X3D platform. The node reached the
live head before each measured episode. The experiment held one target block
at both ingress paths for four slots (48 seconds), then observed the existing
pending-attestation VMS path for 30 seconds after release. It did not change
Prysm's batching, validation, or backend-selection policy.

| Run | VMS calls | Inputs | Calls >=128 | Last call after release (s) |
|---:|---:|---:|---:|---:|
| 1 | 8 | 5,233 | 6 | 22.69 |
| 2 | 6 | 4,344 | 5 | 13.83 |
| 3 | 3 | 1,052 | 2 | 12.50 |
| 4 | 7 | 4,469 | 5 | 11.46 |
| 5 | 4 | 3,489 | 4 | 26.78 |
| **All** | **28** | **18,587** | **22** | **26.78** |

Across all calls, batch-size p50/p95/max is 871/873/874. All 28 calls returned
a valid result. These data characterize the VMS work exposed during the
controlled recovery interval; they are not a comparison between backends.
