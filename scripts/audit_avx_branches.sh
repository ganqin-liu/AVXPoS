#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MAKEFILE="${MAKEFILE:-$ROOT_DIR/makefile}"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/out/ct_audit}"
ASM_DIR="$OUT_DIR/asm"
BRANCH_DIR="$OUT_DIR/branches"
REPORT="${REPORT:-$ROOT_DIR/docs/constant_time_branch_audit.md}"
MAKE_BIN="${MAKE_BIN:-make}"
OBJDUMP_BIN="${OBJDUMP_BIN:-objdump}"
BUILD="${BUILD:-1}"
CLEAN_OUT="${CLEAN_OUT:-1}"

if [[ ! -f "$MAKEFILE" ]]; then
  echo "makefile not found: $MAKEFILE" >&2
  exit 1
fi

if ! command -v "$OBJDUMP_BIN" >/dev/null 2>&1; then
  echo "objdump not found: $OBJDUMP_BIN" >&2
  exit 1
fi

if [[ "$CLEAN_OUT" == "1" ]]; then
  rm -rf "$OUT_DIR"
fi
mkdir -p "$ASM_DIR" "$BRANCH_DIR" "$(dirname "$REPORT")"

# Object | Function | Class | Notes
FUNCTIONS=$(cat <<'FUNCS'
src/aggregate_avx.o|pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec|MAV fused main path|compressed sig uncompress, subgroup checks, scalar mul, hash-to-G2, Miller loop
src/aggregate_avx.o|pairing_chk_n_mul_n_aggr_pk_in_g1_mloop_n_msg32_scalar64_vec|MAV affine main path|affine signature/pubkey/message MAV path
src/aggregate_avx.o|pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec|Aggregate/FAV pairing path|aggregate verify and fast aggregate verify pairing aggregation
src/aggregate_avx.o|miller_loop_mav_scheduled_vec|Miller scheduling selector|public n-based Miller-loop schedule
src/fp12_8x1_avx.o|miller_loop_n_8x|Miller loop 8x|single 8-lane Miller loop
src/fp12_8x1_avx.o|miller_loop_8xn_8x|Miller loop 8xn|8x repeated Miller-loop accumulator
src/fp12_8x1_avx.o|miller_loop_8xn_8x_padded|Miller loop padded 8xn|public empty-lane padding support
src/fp12_8x1_avx.o|hash_to_g2_8x|Hash-to-G2|8-lane hash-to-G2 wrapper
src/fp12_8x1_avx.o|hash_to_g2_4x|Hash-to-G2|4-lane hash-to-G2 wrapper
src/fp12_8x1_avx.o|hash_to_g2_2x|Hash-to-G2|2-lane hash-to-G2 wrapper
src/fp12_8x1_avx.o|groupcheck_g2_8x|Subgroup check|8-lane G2 subgroup check
src/e2_4x_avx.o|groupcheck_g2_4x|Subgroup check|4-lane G2 subgroup check
src/e2_2x_avx.o|groupcheck_g2_2x|Subgroup check|2-lane G2 subgroup check
src/e1batch_avx.o|groupcheck_g1_8x|Subgroup check|8-lane G1 subgroup check
src/e1_4x_avx.o|groupcheck_g1_4x|Subgroup check|4-lane G1 subgroup check
src/e1_2x_avx.o|groupcheck_g1_2x|Subgroup check|2-lane G1 subgroup check
src/e2batch_avx.o|blst_p2s_uncompress_batch8_v8x|Compressed input decode|8-lane compressed G2 signature uncompress
src/e2batch_avx.o|blst_p2s_uncompress_batch4_v4x|Compressed input decode|4-lane compressed G2 signature uncompress
src/e1batch_avx.o|blst_p1s_uncompress_batch8_v8x|Compressed input decode|8-lane compressed G1 public key uncompress
src/e1batch_avx.o|blst_p1s_uncompress_batch4_v4x|Compressed input decode|4-lane compressed G1 public key uncompress
src/e1batch_avx.o|pointe1_v8x_mult_w5|Scalar multiplication|8-lane P1 windowed scalar multiplication
src/e1_4x_avx.o|pointe1_4x_mult_w5|Scalar multiplication|4-lane P1 windowed scalar multiplication
src/e1_2x_avx.o|pointe1_2x_mult_w5|Scalar multiplication|2-lane P1 windowed scalar multiplication
src/e2batch_avx.o|pointe2_v8x_mult_w5|Scalar multiplication|8-lane P2 windowed scalar multiplication
src/e2_4x_avx.o|pointe2_4x_mult_w5|Scalar multiplication|4-lane P2 windowed scalar multiplication
src/e2_2x_avx.o|pointe2_2x_mult_w5|Scalar multiplication|2-lane P2 windowed scalar multiplication
FUNCS
)

objects=()
while IFS='|' read -r obj _fn _class _notes; do
  [[ -z "$obj" ]] && continue
  seen=0
  for existing in "${objects[@]:-}"; do
    if [[ "$existing" == "$obj" ]]; then
      seen=1
      break
    fi
  done
  if [[ "$seen" == "0" ]]; then
    objects+=("$obj")
  fi
done <<< "$FUNCTIONS"

if [[ "$BUILD" == "1" ]]; then
  echo "== build audit objects =="
  (cd "$ROOT_DIR" && "$MAKE_BIN" -f "$MAKEFILE" "${objects[@]}")
fi

extract_function() {
  local obj="$1"
  local fn="$2"
  local out="$3"
  "$OBJDUMP_BIN" -d -Mintel "$ROOT_DIR/$obj" | awk -v fn="$fn" '
    $0 ~ "^[[:xdigit:]]+ <" fn ">:" { in_fn = 1; print; next }
    $0 ~ "^[[:xdigit:]]+ <.*>:" { if (in_fn) in_fn = 0; next }
    in_fn { print }
  ' > "$out"
}

branch_regex='\b(j[a-z]+|loop|jrcxz|cmov[a-z]+|set[a-z]+)\b'
summary_file="$OUT_DIR/function_summary.tsv"
: > "$summary_file"

while IFS='|' read -r obj fn class notes; do
  [[ -z "$obj" || -z "$fn" ]] && continue
  asm_file="$ASM_DIR/${fn}.asm"
  branch_file="$BRANCH_DIR/${fn}.branches"

  if [[ ! -f "$ROOT_DIR/$obj" ]]; then
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$obj" "$fn" "$class" "MISSING_OBJECT" "0" "0" "$notes" >> "$summary_file"
    continue
  fi

  extract_function "$obj" "$fn" "$asm_file"
  if [[ ! -s "$asm_file" ]]; then
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$obj" "$fn" "$class" "MISSING_SYMBOL" "0" "0" "$notes" >> "$summary_file"
    continue
  fi

  grep -nE "$branch_regex" "$asm_file" > "$branch_file" || true
  branch_count=$(wc -l < "$branch_file" | tr -d ' ')
  select_count=$(awk '$0 ~ /(cmov[a-z]+|set[a-z]+)/ { count++ } END { print count + 0 }' "$branch_file")
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$obj" "$fn" "$class" "OK" "$branch_count" "$select_count" "$notes" >> "$summary_file"
done <<< "$FUNCTIONS"

secret_scan_file="$OUT_DIR/scalar_booth_source_scan.txt"
secret_scan_regex='if \(v\[|if \(sign\[lane\]|if \(\(booth_idx\[lane\] >> .*_WBITS\) & 1u\)'
scan_files=(
  "$ROOT_DIR/src/e1batch_avx.c"
  "$ROOT_DIR/src/e1_4x_avx.c"
  "$ROOT_DIR/src/e1_2x_avx.c"
  "$ROOT_DIR/src/e2batch_avx.c"
  "$ROOT_DIR/src/e2_4x_avx.c"
  "$ROOT_DIR/src/e2_2x_avx.c"
)
if command -v rg >/dev/null 2>&1; then
  rg -n "$secret_scan_regex" "${scan_files[@]}" > "$secret_scan_file" || true
else
  grep -En "$secret_scan_regex" "${scan_files[@]}" > "$secret_scan_file" || true
fi
secret_scan_count=$(wc -l < "$secret_scan_file" | tr -d ' ')

now_utc=$(date -u '+%Y-%m-%d %H:%M:%S UTC')
git_head=$(cd "$ROOT_DIR" && git rev-parse --short HEAD 2>/dev/null || echo unknown)
git_status=$(cd "$ROOT_DIR" && git status --short 2>/dev/null | grep -Ev '^\\?\\? src/.*\\.o$' || true)
compiler_line=$(cd "$ROOT_DIR" && "$MAKE_BIN" -f "$MAKEFILE" -pn 2>/dev/null | awk -F' = ' '/^CC = / && !found { print $2; found = 1 }' || true)
compiler_line=${compiler_line:-unknown}
objdump_version=$("$OBJDUMP_BIN" --version | sed -n '1p')

{
  echo "# Constant-Time Branch Audit"
  echo
  echo "Generated: $now_utc"
  echo
  echo "Git HEAD: \`$git_head\`"
  echo
  echo "## Scope"
  echo
  echo "This report audits the generated x86-64 assembly for the AVX Prysm BLS verification path. The verification path has no private signing key, but this audit treats MAV random scalar windows as sensitive and checks that scalar-window table selection is not implemented as secret-dependent control flow."
  echo
  echo "Covered kernel classes: MAV/FAV pairing aggregation, Miller loops, hash-to-G2 dispatch wrappers, subgroup checks, compressed input decode, and P1/P2 8x/4x/2x scalar multiplication."
  echo
  echo "## Method"
  echo
  echo "1. Compile the audited objects with the repository makefile."
  echo "2. Run \`objdump -d -Mintel\` on each object."
  echo "3. Extract each main-path function into \`out/ct_audit/asm/\`."
  echo "4. Extract branch-like instructions matching \`j*\`, \`loop\`, \`jrcxz\`, \`cmov*\`, and \`set*\` into \`out/ct_audit/branches/\`."
  echo "5. Run a focused source scan for scalar Booth-gather branches previously considered secret-sensitive."
  echo
  echo "This is a static audit aid, not a formal constant-time proof. Remaining branches must be interpreted with source context. Public branches include batch-size selectors, fixed loop counters, pointer/null guards, parsing validity checks, and error handling."
  echo
  echo "## Build Inputs"
  echo
  echo "- Root: \`$ROOT_DIR\`"
  echo "- Makefile: \`$MAKEFILE\`"
  echo "- Compiler setting: \`$compiler_line\`"
  echo "- Objdump: \`$objdump_version\`"
  echo
  echo "## Secret-Sensitive Source Pattern Check"
  echo
  echo "Pattern: \`$secret_scan_regex\`"
  echo
  if [[ "$secret_scan_count" == "0" ]]; then
    echo "Result: no scalar Booth-gather source branches matching the secret-sensitive patterns were found."
  else
    echo "Result: $secret_scan_count matching lines require review."
    echo
    echo '```text'
    cat "$secret_scan_file"
    echo '```'
  fi
  echo
  echo "## Function Summary"
  echo
  echo "| Object | Function | Class | Status | Branch-like instructions | cmov/set | Notes |"
  echo "| --- | --- | --- | --- | ---: | ---: | --- |"
  while IFS=$'\t' read -r obj fn class status branch_count select_count notes; do
    echo "| \`$obj\` | \`$fn\` | $class | $status | $branch_count | $select_count | $notes |"
  done < "$summary_file"
  echo
  echo "## Raw Branch Listings"
  echo
  while IFS=$'\t' read -r obj fn class status branch_count select_count notes; do
    echo "### $fn"
    echo
    echo "- Object: \`$obj\`"
    echo "- Class: $class"
    echo "- Status: $status"
    echo "- Branch-like instructions: $branch_count"
    echo "- Notes: $notes"
    echo
    branch_file="$BRANCH_DIR/${fn}.branches"
    if [[ "$status" != "OK" ]]; then
      echo "Function body was not available for disassembly extraction."
    elif [[ ! -s "$branch_file" ]]; then
      echo "No matching branch-like instructions."
    else
      echo '```asm'
      cat "$branch_file"
      echo '```'
    fi
    echo
  done < "$summary_file"
  echo "## Git Status At Generation"
  echo
  if [[ -z "$git_status" ]]; then
    echo "Working tree was clean."
  else
    echo '```text'
    printf '%s\n' "$git_status"
    echo '```'
  fi
} > "$REPORT"

echo "report: $REPORT"
echo "asm: $ASM_DIR"
echo "branches: $BRANCH_DIR"
if [[ "$secret_scan_count" != "0" ]]; then
  echo "warning: $secret_scan_count secret-sensitive source pattern hits require review" >&2
fi
