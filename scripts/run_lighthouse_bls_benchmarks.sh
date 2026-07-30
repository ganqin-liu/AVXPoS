#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
  echo "usage: $0 /path/to/prepared/lighthouse" >&2
  exit 2
fi

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
avxpos_root="$(cd -- "${script_dir}/.." && pwd)"
lighthouse_dir="$(cd -- "$1" && pwd)"
repetitions="${REPETITIONS:-3}"
bench_ms="${BENCH_MS:-1500}"
sizes="${SIZES:-1,2,4,8,16,32,64,128,256,512}"
signers="${SIGNERS:-1}"
output_dir="${OUTPUT_DIR:-${avxpos_root}/out/lighthouse_bls}"

if [[ ! -f "${lighthouse_dir}/crypto/bls/examples/signature_set_bench.rs" ]]; then
  echo "benchmark missing; run prepare_lighthouse_integration.sh first" >&2
  exit 1
fi

mkdir -p "${output_dir}"
export AVXPOS_ROOT="${avxpos_root}"
export LIGHTHOUSE_BLS_BENCH_MS="${bench_ms}"
export LIGHTHOUSE_BLS_BENCH_SIZES="${sizes}"
export LIGHTHOUSE_BLS_BENCH_SIGNERS="${signers}"

for repetition in $(seq 1 "${repetitions}"); do
  cargo run \
    --manifest-path "${lighthouse_dir}/Cargo.toml" \
    --release \
    --quiet \
    -p bls \
    --example signature_set_bench \
    --no-default-features \
    --features supranational \
    >"${output_dir}/blst-signers${signers}-run${repetition}.csv"

  cargo run \
    --manifest-path "${lighthouse_dir}/Cargo.toml" \
    --release \
    --quiet \
    -p bls \
    --example signature_set_bench \
    --features avxpos \
    >"${output_dir}/avxpos-signers${signers}-run${repetition}.csv"
done

python3 "${script_dir}/analyze_lighthouse_bls_benchmarks.py" \
  --output "${output_dir}/summary.md" \
  "${output_dir}"/*-signers"${signers}"-run*.csv

echo "Lighthouse BLS results: ${output_dir}/summary.md"
