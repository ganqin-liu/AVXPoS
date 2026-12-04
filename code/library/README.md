# AVXPoS native backend and Prysm integration

This is the library at the commit used for every AVXPoS result of the paper (build and test commands: top-level
`README.md`).

| Path | Contents |
|---|---|
| `src/`, `include/` | the AVX-512IFMA backend: field and tower arithmetic, point decompression, subgroup checks, hash-to-G2, randomized scalar multiplication, Miller loops and final exponentiation, the range-absorption API (`avxpos4_vms8_accumulate`, `_commit`, `_finalverify`), and the per-host measured schedules (`pairing_r52_schedule.c`, `host_profile.h`) |
| `src/generated/`, `scripts/gen_*.py` | generated kernels and their generators; `make check-generated` regenerates every file and compares it byte for byte |
| `experiments/` | the measured schedule selections (`*-selection.json`, `miller-schedule.json`) that the generators and the schedule tables use |
| `scripts/check_*.py`, `docs/` | bound checks of the lazy-reduction ranges, and the kernel contracts |
| `tests/`, `bench/` | native tests against `blst` and against reference implementations, and native benchmarks |
| `integration/prysm/` | Prysm `develop` (after v7.1.2) with the AVXPoS integration: `crypto/bls/blst/` (range planner, cgo bridge `avxbridge/bridge4.*`, worker calibration, differential and lifecycle tests `backend4_*_test.go`) and the BLS tracer `crypto/bls/trace/` |
| `integration/bindings`, `integration/src`, `integration/src_blst` | copies of the corresponding directories of `code/base-backend` used by the Prysm build |
| `scripts/build_prysm4.py`, `scripts/validate_avxpos4.py` | builds the native archive with a verified profile and the Prysm test binaries (`--trace`, `--race`, `--beacon`); runs the native tests, sanitizer builds, and the Prysm tests |
