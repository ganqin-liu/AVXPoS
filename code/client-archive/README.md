# Library archive for the Rust clients

The Lighthouse and Grandine adapters compile their own C bridge and link the AVXPoS library without the members they
replace. `make_opt_subset.sh` builds that archive (`libavxpos4_opt.a`) from the library archive of `code/library`:
it checks the archive's SHA-256 and removes, with `ar` only, the 18 members that the adapters compile themselves from
`code/base-backend/src`. `closure.py` lists the archive members reachable from given entry symbols, which checks that
the subset is complete.

- `lh_tests_opt.sh`, `gr_tests_opt.sh`: the clients' BLS tests with the adapter; `tests.txt` lists the Lighthouse
  `beacon_chain` tests that run with it;
- `lh_release_opt.sh`, `gr_release_opt.sh`: release builds of the benchmark binaries;
- `lighthouse-opt_differential.rs`: the Lighthouse differential test against `blst` (random batches at several
  worker counts, invalid signatures at several positions, signatures outside the subgroup).

The benchmark runs and client-path tests of the paper are driven by `code/harnesses/clients-bench/`.
