#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

RANGE_START="${RANGE_START:-2}"
RANGE_END="${RANGE_END:-6}"
BENCH_ITER="${BENCH_MUL_ITER:-20000}"
WARM_ITER="${BENCH_WARM_ITER:-2000}"
HASH_ITER="${BENCH_HASH_ITER:-1}"
G1_ITER="${BENCH_G1_ITER:-1}"
GRP_ITER="${BENCH_GRP_ITER:-1}"
UNCOMP_ITER="${BENCH_UNCOMP_ITER:-1}"
MILLER_ITER="${BENCH_MILLER_ITER:-1}"
MAKE_JOBS="${MAKE_JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 8)}"
CC_BIN="${CC_BIN:-}"
RESULT_DIR="${RESULT_DIR:-$ROOT_DIR/out/scalar_window_tuning}"
mkdir -p "$RESULT_DIR"

BASE_CFLAGS="-O3 -fomit-frame-pointer -m64 -mbmi2 -fwrapv -mtune=native -march=native -z noexecstack -w"
if [[ -n "$CC_BIN" ]]; then
  MAKE_CC=(CC="$CC_BIN")
else
  MAKE_CC=()
fi

variants=(
  "g1_1x|WINDOWSIZEGLV_1X|scalar_mul_g1_1x"
  "g1_2x|POINTE1_2X_WBITS|scalar_mul_g1_2x"
  "g1_4x|POINTE1_4X_WBITS|scalar_mul_g1_4x"
  "g1_8x|POINTE1_8X_WBITS|scalar_mul_g1_8x"
  "g2_1x|WINDOWSIZEGLS_1X|scalar_mul_g2_1x"
  "g2_2x|POINTE2_2X_WBITS|scalar_mul_g2_2x"
  "g2_4x|POINTE2_4X_WBITS|scalar_mul_g2_4x"
  "g2_8x|POINTE2_8X_WBITS|scalar_mul_g2_8x"
)

build_and_run() {
  local macro="$1"
  local value="$2"
  local log_path="$3"
  local cflags="$BASE_CFLAGS -D${macro}=${value}"

  make clean >/dev/null
  make -j"$MAKE_JOBS" "${MAKE_CC[@]}" CFLAGS="$cflags" midlevelbench >/dev/null
  BENCH_HASH_ITER="$HASH_ITER" \
  BENCH_G1_ITER="$G1_ITER" \
  BENCH_GRP_ITER="$GRP_ITER" \
  BENCH_MUL_ITER="$BENCH_ITER" \
  BENCH_UNCOMP_ITER="$UNCOMP_ITER" \
  BENCH_MILLER_ITER="$MILLER_ITER" \
  BENCH_WARM_ITER="$WARM_ITER" \
  ./midlevelbench >"$log_path"
}

extract_cycles() {
  local bench_name="$1"
  local log_path="$2"

  awk -v bench="$bench_name" '
    index($0, "[bench] " bench) {
      for (i = 1; i <= NF; i++) {
        if ($i == ":") {
          gsub(/[^0-9.]/, "", $(i+1))
          if ($(i+1) != "") {
            print $(i+1)
            exit
          }
        }
      }
    }
  ' "$log_path"
}

printf "variant,macro,wbits,cycles_per_batch,log\n" | tee "$RESULT_DIR/summary.csv"

for entry in "${variants[@]}"; do
  IFS='|' read -r variant macro bench_name <<<"$entry"
  best_w=""
  best_cycles=""
  variant_csv="$RESULT_DIR/${variant}.csv"
  printf "wbits,cycles_per_batch,log\n" >"$variant_csv"

  echo "== tuning $variant via $macro =="
  for ((w = RANGE_START; w <= RANGE_END; w++)); do
    log_path="$RESULT_DIR/${variant}_w${w}.log"
    echo "  - wbits=$w"
    build_and_run "$macro" "$w" "$log_path"
    cycles="$(extract_cycles "$bench_name" "$log_path")"
    if [[ -z "$cycles" ]]; then
      echo "failed to parse benchmark line for $variant wbits=$w" >&2
      exit 1
    fi
    printf "%s,%s,%s\n" "$w" "$cycles" "$log_path" >>"$variant_csv"
    printf "%s,%s,%s,%s,%s\n" "$variant" "$macro" "$w" "$cycles" "$log_path" >>"$RESULT_DIR/summary.csv"

    if [[ -z "$best_cycles" ]] || awk "BEGIN { exit !($cycles < $best_cycles) }"; then
      best_cycles="$cycles"
      best_w="$w"
    fi
  done

  echo "  best: $variant -> wbits=$best_w cycles/batch=$best_cycles"
  echo
done

echo "== best windows =="
for entry in "${variants[@]}"; do
  IFS='|' read -r variant _ _ <<<"$entry"
  best_line="$(awk -F',' '
    NR == 2 { best = $2 + 0; bestw = $1; bestlog = $3 }
    NR > 2 && ($2 + 0) < best { best = $2 + 0; bestw = $1; bestlog = $3 }
    END { printf "%s,%s,%s", bestw, best, bestlog }
  ' "$RESULT_DIR/${variant}.csv")"
  IFS=',' read -r best_w best_cycles best_log <<<"$best_line"
  printf "%-6s wbits=%s cycles/batch=%s log=%s\n" "$variant" "$best_w" "$best_cycles" "$best_log"
done
