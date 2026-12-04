# Lighthouse v8.2.1 adapter

`lighthouse-v8.2.1-avxpos.patch` applies to Lighthouse tag `v8.2.1` (b263df5) with `git apply` and adds:

- `crypto/avxpos_backend/`: the Rust crate and C bridge (`lighthouse_bridge.c`) that call the AVXPoS VMS kernels
  (`avxpos4_vms8_accumulate/_commit/_finalverify`); `build.rs` compiles the bridge and links the AVXPoS archive.
- `crypto/bls/src/impls/blst.rs`: with feature `avxpos`, `verify_signature_sets` first offers the batch to AVXPoS.
  Aggregate public keys cross the boundary in affine form (no compress/decompress round trip; a single-key set passes
  its key unchanged); signatures cross compressed and are decompressed and subgroup-checked inside the native ranges,
  in place of Lighthouse's sequential per-set check. Inputs outside the native contract (an empty signature, a set
  without keys, a signature that fails decompression or the subgroup check) return `None`, and Lighthouse's unchanged
  upstream body decides the batch.
- `crypto/bls/examples/signature_set_bench.rs`: the benchmark used in the paper.

Build:

```
AVXPOS_ROOT=<artifact>/code/base-backend AVXPOS_LIB=opt AVXPOS_OPT_LIB=<dir>/libavxpos4_opt.a \
AVXPOS4_INCLUDE=<dir>/include cargo build --release -p bls --example signature_set_bench --features avxpos
```

where `libavxpos4_opt.a` and `include/` come from `../client-archive/make_opt_subset.sh`. The `$WORK/port-opt/...`
paths in `build.rs` are only fallbacks used when those variables are unset.

Validation used for the paper: `cargo test -p avxpos_backend` (3/3), `cargo test -p bls --features avxpos` (38/38),
`../client-archive/lighthouse-opt_differential.rs` (widths 1-100; wrong signature, wrong message, and an on-curve
signature outside the subgroup; workers 1/2/4; 60 valid batches accepted and 684 invalid rejected, all in agreement
with `blst`), and the 15 client-path `beacon_chain` tests (`../client-archive/tests.txt`).
