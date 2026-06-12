#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PRYSM_DIR="$ROOT_DIR/prysm-develop"

if [[ ! -d "$PRYSM_DIR" ]]; then
  echo "prysm-develop not found under $ROOT_DIR" >&2
  exit 1
fi

if [[ -x /usr/local/go/bin/go ]]; then
  GO_BIN=/usr/local/go/bin/go
else
  GO_BIN="$(command -v go)"
fi

if [[ -z "${GO_BIN:-}" ]]; then
  echo "go binary not found" >&2
  exit 1
fi

TIMESTAMP="$(date +%Y%m%d-%H%M%S)"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/docs/results/prysm-rate-sweep-$TIMESTAMP}"
mkdir -p "$OUT_DIR"

GOCACHE_DIR="${GOCACHE_DIR:-/tmp/gocache}"
GOMODCACHE_DIR="${GOMODCACHE_DIR:-/tmp/gomodcache}"
mkdir -p "$GOCACHE_DIR" "$GOMODCACHE_DIR"

if command -v nproc >/dev/null 2>&1; then
  DEFAULT_PROCS="$(nproc)"
else
  DEFAULT_PROCS=32
fi
export GOMAXPROCS="${GOMAXPROCS:-$DEFAULT_PROCS}"
export CGO_CFLAGS_ALLOW="${CGO_CFLAGS_ALLOW:-.*}"
export GOCACHE="$GOCACHE_DIR"
export GOMODCACHE="$GOMODCACHE_DIR"

SUMMARY_MD="$OUT_DIR/summary.md"
RUNNER_TXT="$OUT_DIR/runner.txt"

cat >"$RUNNER_TXT" <<EOF
timestamp=$TIMESTAMP
root_dir=$ROOT_DIR
prysm_dir=$PRYSM_DIR
go_bin=$GO_BIN
gomaxprocs=$GOMAXPROCS
gocache=$GOCACHE
gomodcache=$GOMODCACHE
hostname=$(hostname)
kernel=$(uname -srvmo)
cpu_model=$(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2- | xargs || true)
logical_cpus=$(nproc 2>/dev/null || echo unknown)
EOF

run_case() {
  local backend="$1"
  local test_name="$2"
  local log_file="$3"

  (
    cd "$PRYSM_DIR"
    PRYSM_BLS_BACKEND="$backend" \
      "$GO_BIN" test ./crypto/bls/blst \
      -run "^${test_name}\$" \
      -count=1 -v
  ) | tee "$log_file"
}

extract_plateau_line() {
  local log_file="$1"
  local pattern="$2"
  awk -v pat="$pattern" '
    $0 ~ pat {
      line = $0
    }
    END {
      if (line != "") {
        print line
      }
    }
  ' "$log_file"
}

append_section() {
  local title="$1"
  local backend="$2"
  local log_file="$3"
  local pattern="$4"
  local plateau
  plateau="$(extract_plateau_line "$log_file" "$pattern")"
  {
    echo "## $title $backend"
    echo
    echo '```text'
    if [[ -n "$plateau" ]]; then
      echo "$plateau"
    else
      echo "plateau line not found"
    fi
    echo '```'
    echo
    echo "log: $(basename "$log_file")"
    echo
  } >>"$SUMMARY_MD"
}

ATTN_AVX_LOG="$OUT_DIR/attestation_avx.log"
ATTN_BLST_LOG="$OUT_DIR/attestation_blst.log"
SYNC_AVX_LOG="$OUT_DIR/sync_committee_avx.log"
SYNC_BLST_LOG="$OUT_DIR/sync_committee_blst.log"

run_case avx TestBeaconNodeAttestationRateSweep "$ATTN_AVX_LOG"
run_case blst TestBeaconNodeAttestationRateSweep "$ATTN_BLST_LOG"
run_case avx TestBeaconNodeSyncCommitteeRateSweep "$SYNC_AVX_LOG"
run_case blst TestBeaconNodeSyncCommitteeRateSweep "$SYNC_BLST_LOG"

cat >"$SUMMARY_MD" <<EOF
# Prysm Beacon Rate Sweep Summary

- timestamp: \`$TIMESTAMP\`
- hostname: \`$(hostname)\`
- go: \`$("$GO_BIN" version)\`
- GOMAXPROCS: \`$GOMAXPROCS\`
- logs dir: \`$OUT_DIR\`

## Host

\`\`\`text
$(cat "$RUNNER_TXT")
\`\`\`

EOF

append_section "Attestation" "AVX" "$ATTN_AVX_LOG" "target_calls_per_sec="
append_section "Attestation" "BLST" "$ATTN_BLST_LOG" "target_calls_per_sec="
append_section "SyncCommittee" "AVX" "$SYNC_AVX_LOG" "target_calls_per_sec="
append_section "SyncCommittee" "BLST" "$SYNC_BLST_LOG" "target_calls_per_sec="

cat <<EOF
Done.
Logs: $OUT_DIR
Summary: $SUMMARY_MD
EOF
