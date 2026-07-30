#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
  echo "usage: $0 /path/to/prepared/lighthouse" >&2
  exit 2
fi

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
avxpos_root="$(cd -- "${script_dir}/.." && pwd)"
lighthouse_dir="$(cd -- "$1" && pwd)"

if ! grep -q '^avxpos = ' "${lighthouse_dir}/crypto/bls/Cargo.toml"; then
  echo "integration is not prepared; run prepare_lighthouse_integration.sh first" >&2
  exit 1
fi

export AVXPOS_ROOT="${avxpos_root}"
export RUST_BACKTRACE=1

cargo test \
  --manifest-path "${lighthouse_dir}/Cargo.toml" \
  -p bls \
  --features avxpos
