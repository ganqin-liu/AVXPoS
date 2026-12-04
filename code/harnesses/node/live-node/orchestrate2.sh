#!/usr/bin/env bash
# Second attempt (2026-11-14 17:20 CST): T1 failed at start (run_t1.sh needs ARTIFACT); the first backfill attempt was stopped
# after 3 minutes because forward sync from the 5-day-old base (~35k slots at ~2 slots/s) exceeds its 4 h head wait.
# Order now: T1 opt on the i3, then the backfill on Zen 5 with a 10 h head wait under a new label.
set -uo pipefail
R=$WORK; N=$R/node-T1; Z=user@zen5-host; ZN=$WORK_ZEN5/node-T2
say(){ echo "[$(date -u +%FT%TZ)] $*"; }
zs(){ ssh -o BatchMode=yes -o ConnectTimeout=20 $Z "$@"; }
zs "pgrep -af \"[b]eacon-chain\"" && { say "ERROR a beacon node is running on Zen 5"; exit 1; }
for i in $(seq 1 60); do l=$(cut -d" " -f1 /proc/loadavg); awk -v l=$l "BEGIN{exit !(l<1.0)}" && break; sleep 30; done
say "T1 opt on the i3 (load $(cut -d" " -f1 /proc/loadavg))"
cd $N/i3 && ARTIFACT=$ARTIFACT BACKEND=opt MATRIX_LABEL=revision-t1-opt-$(date -u +%Y%m%dT%H%M%SZ) bash run_t1.sh both > $N/logs/t1-opt.log 2>&1
rc=$?; say "T1 rc=$rc"; tail -4 $N/logs/t1-opt.log
pgrep -af "[p]rysm-beacon-chain-opt" && { say "ERROR T1 beacon still running"; exit 1; }
say "backfill opt on Zen 5"
zs "cd $ZN && MATRIX_LABEL=revision-backfill-b128-opt-r2 T2_HEAD_WAIT_SECONDS=36000 T2_CAP_SECONDS=46800 setsid nohup bash run_backfill_opt.sh > logs/t2-driver-r2.log 2>&1 < /dev/null & echo started"
sleep 60
while zs "pgrep -f \"[r]un_backfill_opt.sh\" >/dev/null"; do sleep 300; done
zs "tail -4 $ZN/logs/t2-driver-r2.log"
say "ALL DONE"
