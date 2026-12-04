# Reference backend used by the library build

Parts of an earlier AVX-512 BLS12-381 backend and of `blst`, which the library build expects at `$ARTIFACT`:

- `bindings/`, `libblst.a`, `src_blst/`, `build_blst/`, `build.sh`: `blst` headers, the prebuilt static library, and
  its sources and build scripts;
- `src/`: AVX-512 kernels that the library's tests and benchmarks use as an independent oracle, and the reference
  aggregation routine from which `scripts/gen_vms8_route.py` derives the VMS route;
- `prysm-develop/crypto/bls/blst/avxbridge/`: the C bridge that `test_verify` compiles as a read-only reference.

Set `export ARTIFACT=$PWD/code/base-backend` before building `code/library`. None of this code is on the verification
path that the paper evaluates; the evaluated backend is `code/library`.
