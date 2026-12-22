# Validation campaign (Sec. 5)

The campaign ran on the reference host on 2026-11-15 (UTC) against library commit `c7c0737`, native archive SHA-256
`83e1e0fe4cdd228eaef6dd89ab8c8c8d133fcea73c550cd5c9d9cf00c91fe6fd` (`logs/00-driver.log`). The driver is
`code/harnesses/validation/scripts/run_validation.sh`.

| Paper | Files |
|---|---|
| 9,890 cases (9,575 in the matrix and 315 with inactive lanes), rejections and accepted retries | `results/campaign-full/`; the same cases under the race detector: `results/campaign-race/`, `logs/14-campaign-race.log` |
| 1.84 million fuzz inputs (161,676 batch-verification and 1,674,658 encoding inputs) | `logs/15-fuzz-vms.log`, `logs/16-fuzz-encoding.log`; corpus in `results/fuzz/` |
| sanitizers and race detector | `library-tests/` (the library's own tests, see the top-level README), `results/rerun-c/`, `logs/05-go-race.log` |

The campaign tests are `backend4_campaign_test.go` and `backend4_campaign_fuzz_test.go` in
`code/library/integration/prysm/crypto/bls/blst/`. Their header comments were reworded after the campaign; the code is
unchanged, but the SHA-256 of the published files therefore differs from the one recorded in `logs/00-driver.log`:

| File | SHA-256 as run (in the log) | SHA-256 as published |
|---|---|---|
| `backend4_campaign_test.go` | `3a24c8c43ea2b4d8be1c025b4e0b06c6af8ea675c416ef4a7ffafb82686b0f16` | `35218ef4b16448ab4f9a6d53e95e22fb2dac170c685ccecb2ba9b95b9fa11060` |
| `backend4_campaign_fuzz_test.go` | `02f49a63b5f088e6a25156a8dd61eaff0fc6ed5eaca395fa161d788bb7b5b942` | `be14ff9d5bbe15e965ba78032448c785407935ddd5fee741edd4384a3ae563cc` |
