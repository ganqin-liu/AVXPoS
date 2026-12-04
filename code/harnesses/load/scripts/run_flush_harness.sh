#!/usr/bin/env bash
# Controlled flush-interval experiment, i3. 2026-11-09.
# Real Prysm batch verifier (validateWithBatchVerifier + verifierRoutine) driven by the load harness, built from the
# FIXED avxpos4 with the PRYSM_BLS_FLUSH_MS patch (load-harness/i3-work, revision library). Identical inputs: within a repetition
# every cell uses the same POLLUTION_SEED, so blst and opt at 5/10/20 ms see the same Poisson stream (same arrival
# times, keys, messages; mainnet-like equal-message collapse). No invalid items.
# Rates: 2100/s (= i3 all-subnets T1: 2022/2101 gossip requests/s) and 80/s (= i3 default T1: 77/75 req/s).
# Cells: rate x flush {5,10,20} ms x backend x REPS (3); DUR s each (60). Backend order alternates per repetition.
# Per cell also the wall/user/sys CPU of the test process (signature precompute is identical across cells of a rep).
set -uo pipefail
LH=$WORK/load-harness
BIN=$LH/i3-work/build/sync-harness.test
OUT="${OUT:-$LH/i3-results/flush-harness-$(date -u +%Y%m%dT%H%M%SZ)}"
DUR="${DUR:-60}"; REPS="${REPS:-3}"; RATES="${RATES:-2100 80}"; INTERVALS="${INTERVALS:-5 10 20}"
mkdir -p "$OUT"; MAN="$OUT/manifest.tsv"
printf 'cell\tbackend\trate\tflush_ms\trep\tseed\trc\twall_s\tuser_s\tsys_s\tresult\n' >"$MAN"
{ date; uname -srm; sha256sum "$BIN"; cat /sys/devices/system/cpu/intel_pstate/no_turbo; cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor; uptime; } >"$OUT/environment.txt"
for rep in $(seq 1 "$REPS"); do
  if (( rep % 2 )); then ORDER="blst opt"; else ORDER="opt blst"; fi
  for rate in $RATES; do for ms in $INTERVALS; do for be in $ORDER; do
    name="rate${rate}_flush${ms}ms_rep${rep}"; cell="$OUT/$be/$name"; mkdir -p "$cell"; : >"$cell/trace.jsonl"
    res=$(env PRYSM_BLS_BACKEND="$be" PRYSM_BLS_TRACE_FILE="$cell/trace.jsonl" PRYSM_BLS_TRACE_BUFFER=262144 PRYSM_BLS_FLUSH_MS="$ms" \
        POLLUTION_OUT="$cell" POLLUTION_RATIO=0 POLLUTION_POSITION=random POLLUTION_RATE="$rate" POLLUTION_DURATION_S="$DUR" \
        POLLUTION_SEED="$rep" GOMAXPROCS=4 \
        python3 -I -c 'import subprocess,sys,resource,time
t=time.time(); r=subprocess.call(sys.argv[2:], stdout=open(sys.argv[1],"w"), stderr=subprocess.STDOUT); u=resource.getrusage(resource.RUSAGE_CHILDREN)
print(f"{r}\t{time.time()-t:.2f}\t{u.ru_utime:.2f}\t{u.ru_stime:.2f}")' "$cell/test.log" "$BIN" -test.run '^TestPollutionHarness$' -test.count=1 -test.v -test.timeout 30m)
    verdict=$(grep -E '^(--- |PASS|FAIL|ok)' "$cell/test.log" | head -1 | tr -d '\t')
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$name" "$be" "$rate" "$ms" "$rep" "$rep" "$res" "$verdict" >>"$MAN"
    echo "$(date +%T) $be $name $res $verdict"
  done; done; done
done
python3 -I $LH/src/analyze_pollution.py --root "$OUT" --out "$OUT/analysis" >"$OUT/analysis.log" 2>&1; echo "analyze rc=$?"
python3 -I - "$OUT" <<'PY' | tee "$OUT/flush-table.md"
import csv,sys,statistics as st,collections
out=sys.argv[1]
man={(r['backend'],r['cell']):r for r in csv.DictReader(open(out+'/manifest.tsv'),delimiter='\t')}
rows=list(csv.DictReader(open(out+'/analysis/summary.csv')))
g=collections.defaultdict(list)
for r in rows:
    be=r['backend']; c=r['cell']; rate=int(float(r['rate'])); ms=int(c.split('flush')[1].split('ms')[0])
    m=man.get((be,c),{}); r['_cpu']=float(m.get('user_s',0) or 0)+float(m.get('sys_s',0) or 0)
    g[(rate,ms,be)].append(r)
def med(l,k):
    v=[float(x[k]) for x in l if x.get(k) not in ('', 'nan', None)]
    return st.median(v) if v else float('nan')
print('# Controlled flush-interval cells (median of reps; identical seeded streams per rep)\n')
print('| rate/s | flush ms | backend | n | pass | batches/s | requests p50/p95 | after-agg p50/p95/p99 | verifier busy % | batch CPU ms/s | valid latency p50/p95/p99 ms | limit flushes | in-flight p99 | process CPU s |')
print('|---:|---:|---|---:|---|---:|---|---|---:|---:|---|---:|---:|---:|')
for (rate,ms,be),l in sorted(g.items(), key=lambda x:(-x[0][0],x[0][1],x[0][2])):
    print(f"| {rate} | {ms} | {be} | {len(l)} | {sum(x['test_pass'] in ('True','true','1') for x in l)}/{len(l)} | {med(l,'batches_per_s'):.1f} | {med(l,'requests_p50'):.0f}/{med(l,'requests_p95'):.0f} | {med(l,'after_agg_p50'):.0f}/{med(l,'after_agg_p95'):.0f}/{med(l,'after_agg_p99'):.0f} | {100*med(l,'verifier_busy_frac'):.2f} | {med(l,'batch_cpu_ms_per_s'):.1f} | {med(l,'lat_valid_p50_ms'):.2f}/{med(l,'lat_valid_p95_ms'):.2f}/{med(l,'lat_valid_p99_ms'):.2f} | {med(l,'flush_limit'):.0f} | {med(l,'inflight_p99'):.0f} | {st.median(x['_cpu'] for x in l):.1f} |")
PY
echo "FLUSH HARNESS DONE: $OUT"
