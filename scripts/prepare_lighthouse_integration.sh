#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
  echo "usage: $0 /path/to/lighthouse" >&2
  exit 2
fi

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
avxpos_root="$(cd -- "${script_dir}/.." && pwd)"
lighthouse_dir="$(cd -- "$1" && pwd)"
expected_commit="b263df596671a2bd42bf1034e1cdc8188ba8a9b0"
patch_file="${avxpos_root}/integrations/lighthouse/lighthouse-v8.2.1-avxpos.patch"
adapter_src="${avxpos_root}/integrations/lighthouse/avxpos_backend"
adapter_dst="${lighthouse_dir}/crypto/avxpos_backend"
bench_src="${avxpos_root}/integrations/lighthouse/signature_set_bench.rs"
bench_dst="${lighthouse_dir}/crypto/bls/examples/signature_set_bench.rs"

actual_commit="$(git -C "${lighthouse_dir}" rev-parse HEAD)"
if [[ "${actual_commit}" != "${expected_commit}" ]]; then
  echo "expected Lighthouse ${expected_commit}, found ${actual_commit}" >&2
  exit 1
fi

mkdir -p "${adapter_dst}"
cp -R "${adapter_src}/." "${adapter_dst}/"
mkdir -p "$(dirname -- "${bench_dst}")"
cp "${bench_src}" "${bench_dst}"

if grep -q '^avxpos = ' "${lighthouse_dir}/crypto/bls/Cargo.toml"; then
  echo "Lighthouse AVXPoS patch is already present; refreshed adapter and benchmark"
  exit 0
fi
git -C "${lighthouse_dir}" apply --unidiff-zero --check "${patch_file}"
git -C "${lighthouse_dir}" apply --unidiff-zero "${patch_file}"

echo "Prepared Lighthouse v8.2.1 AVXPoS integration at ${lighthouse_dir}"
echo "Build with: AVXPOS_ROOT=${avxpos_root} cargo test -p bls --features avxpos"
