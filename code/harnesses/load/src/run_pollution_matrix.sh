#!/bin/bash
# Run the invalid-batch pollution matrix for one backend.
#   usage: run_pollution_matrix.sh <sync-harness.test> <blst|opt|avx> <out-root> [duration_s]
# Cells: ratio {0,0.001,0.01,0.1} x position {random,clustered} x rate {2400,12000}/s
# (ratio 0 has a single position). One process per cell; trace to <cell>/trace.jsonl.
set -uo pipefail
BIN=$(readlink -f "$1"); BACKEND="$2"; OUT=$(readlink -f -m "$3"); DUR="${4:-20}"
RATIOS="${RATIOS:-0 0.001 0.01 0.1}"; RATES="${RATES:-2400 12000}"; POSITIONS="${POSITIONS:-random clustered}"
mkdir -p "$OUT/$BACKEND"; MAN="$OUT/$BACKEND/manifest.tsv"
printf 'cell\tratio\tposition\trate\tduration_s\trc\tresult\n' > "$MAN"
for ratio in $RATIOS; do for rate in $RATES; do
  if [[ "$ratio" == 0 ]]; then poss=random; else poss="$POSITIONS"; fi
  for pos in $poss; do
    cell="$OUT/$BACKEND/r${ratio}_${pos}_rate${rate}"; mkdir -p "$cell"
    : > "$cell/trace.jsonl"   # the tracer appends; start from an empty file (items/queue/meta are truncated by the harness)
    env PRYSM_BLS_BACKEND="$BACKEND" PRYSM_BLS_TRACE_FILE="$cell/trace.jsonl" PRYSM_BLS_TRACE_BUFFER=262144 \
        POLLUTION_OUT="$cell" POLLUTION_RATIO="$ratio" POLLUTION_POSITION="$pos" POLLUTION_RATE="$rate" \
        POLLUTION_DURATION_S="$DUR" GOMAXPROCS="${GOMAXPROCS:-4}" \
        nice -n "${NICE:-10}" "$BIN" -test.run '^TestPollutionHarness$' -test.count=1 -test.v -test.timeout 30m > "$cell/test.log" 2>&1
    rc=$?; res=$(grep -E '^(--- |PASS|FAIL|ok)' "$cell/test.log" | head -1 | tr -d '\t')
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$(basename "$cell")" "$ratio" "$pos" "$rate" "$DUR" "$rc" "$res" >> "$MAN"
    echo "$(date +%T) $BACKEND $(basename "$cell") rc=$rc $res"
  done
done; done
echo "MATRIX DONE $BACKEND"
