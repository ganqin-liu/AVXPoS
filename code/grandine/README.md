# Grandine 2.0.6 adapter

`grandine-2.0.6-avxpos.patch` applies to Grandine tag `2.0.6` (70a5c7e) with `git apply` and adds:

- `bls/avxpos_backend/`: the Rust crate and C bridge (`grandine_bridge.c`) that call the AVXPoS VMS kernels
  (`avxpos4_vms8_accumulate/_commit/_finalverify`); `build.rs` compiles the bridge and links the AVXPoS archive.
- `bls/bls-blst/src/signature.rs`: with feature `avxpos`, `Signature::multi_verify` first offers the batch (messages,
  signatures, public keys, and Grandine's own random scalars) to AVXPoS. Inputs outside the native contract return
  `None`, and Grandine's unchanged upstream body decides the batch. Unit tests compare both paths on valid and invalid
  batches.
- `bls/bls-blst/examples/multi_verify_bench.rs`: the benchmark used in the paper (`GRANDINE_BLS_BENCH_SIZES`,
  `GRANDINE_BLS_BENCH_MS`, `GRANDINE_BLS_BENCH_SIGNERS`; CSV output).

Build, with the library archive prepared as for Lighthouse (`../client-archive/`):

```
AVXPOS_ROOT=<artifact>/code/base-backend AVXPOS_LIB=opt AVXPOS_OPT_LIB=<dir>/libavxpos4_opt.a AVXPOS4_INCLUDE=<dir>/include \
  cargo build --release -p bls-blst --example multi_verify_bench --features avxpos
```

The client-path tests of the paper (710 state-transition and 336 fork-choice consensus-specification cases, with every
batch call answered by the native kernel and checked against `blst`) are run by
`../harnesses/clients-bench/client-path/` (`run_spec_tests.sh`, `run_client_path_tests.sh`).
