#!/bin/bash
# Summarises AVXPOS_TRACE lines of an avxpos run and its control run.
# Usage: summarize_traces.sh AVXPOS_LOG CONTROL_LOG
A=$1; C=$2
echo "== avxpos log: $A"
echo "multi_verify calls: $(grep -c 'AVXPOS_TRACE call=' "$A")"
for key in path native agree subgroup_rejected unavailable; do
  grep -oE "$key=(avxpos-native|blst-fallback|blst|Some\((true|false)\)|None|true|false)" "$A" | sort | uniq -c
done
echo "lines containing agree=false: $(grep -c "agree=false" "$A")  (agree= tokens merged with interleaved test output, e.g. agree=oktrue: $(grep -oE "agree=[a-z]*(true|false)" "$A" | grep -vcE "agree=(true|false)$"))"
echo "batch sizes (n:count): $(grep -oE 'AVXPOS_TRACE call=[0-9]+ n=[0-9]+' "$A" | awk '{print $3}' | sed 's/n=//' | sort -n | uniq -c | awk '{printf "%s:%s ", $2, $1}')"
echo "native ranges per call (ranges:count): $(grep -oE 'ranges=\[[^]]*\]' "$A" | awk -F'\\),' '{print NF}' | sort -n | uniq -c | awk '{printf "%s:%s ", $2, $1}')"
echo "== control log: $C"
echo "multi_verify calls: $(grep -c 'AVXPOS_TRACE call=' "$C")"
grep -oE 'path=[a-z-]+' "$C" | sort | uniq -c
grep -oE 'verdict=(true|false)' "$C" | sort | uniq -c
ex() { grep -oE 'AVXPOS_TRACE call=[0-9]+ n=[0-9]+ path=[a-z-]+ (native=Some\((true|false)\)|native=None|verdict=(true|false))' "$1" | sed -E 's/.* (n=[0-9]+) path=[a-z-]+ (native=Some\(|native=|verdict=)([a-zA-Z]+).*/\1 \3/' | sort | uniq -c; }
if diff <(ex "$A") <(ex "$C") > /dev/null; then echo "MULTISET (n, verdict) avxpos == control: SAME"; else echo "MULTISET (n, verdict) avxpos vs control: DIFFERENT"; diff <(ex "$A") <(ex "$C"); fi
