# ---------- (2) pollution matrix: Prysm fallback (base), bisection k=25 (Teku default) and k=2, both backends
idle_gate pollution
M=$E/load/results; BIN=$E/load/build/sync-harness.test
pass(){ # $1 pass name, $2 rates, $3 arm order
  for arm in $3; do v=${arm%-*}; be=${arm#*-}
    case $v in base) k=0;; b25) k=25;; b2) k=2;; esac
    log "pollution $1 $arm start"; check_quiet "pollution $1 $arm"
    PRYSM_BLS_BISECT_MIN=$k RATES="$2" GOMAXPROCS=4 NICE=0 bash $LS/run_pollution_matrix.sh $BIN $be $M/$1/$v 20 > $E/logs/pollution-$1-$arm.log 2>&1
    log "pollution $1 $arm $(tail -1 $E/logs/pollution-$1-$arm.log)"
  done; }
pass r1 2400 "base-blst base-opt b25-blst b25-opt b2-blst b2-opt"
pass r2 2400 "b2-opt b2-blst b25-opt b25-blst base-opt base-blst"
pass hi 12000 "base-blst base-opt b25-blst b25-opt b2-blst b2-opt"
snapshot "after pollution"
for p in r1 r2 hi; do for v in base b25 b2; do python3 -I $LS/analyze_pollution.py --root $M/$p/$v --out $M/$p/$v/analysis > $E/logs/analyze-$p-$v.log 2>&1; done; done
log "ALL DONE"
