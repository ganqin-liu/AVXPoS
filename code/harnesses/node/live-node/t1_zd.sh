#!/usr/bin/env bash
# T1 re-run on the zero-digit-fixed library (opt-lib/fi c7c0737): rebuild the i3 beacon exactly as build_beacon.sh does
# (separate build dir, old 9a12bfa binary kept), then the two live windows (default, all-subnets) against the Zen 5 Geth.
set -uo pipefail
export ARTIFACT=$ARTIFACT   # read only
R=$WORK; N=$R/node-T1; W=$N/build-zd; Z=user@zen5-host
say(){ echo "[$(date -u +%FT%TZ)] $*"; }
say "commit $(git -C $R/opt-lib/fi log --oneline -1)"
[ -f $N/i3/bin-opt/prysm-beacon-chain-opt-9a12bfa ] || cp -a $N/i3/bin-opt/prysm-beacon-chain-opt $N/i3/bin-opt/prysm-beacon-chain-opt-9a12bfa
mkdir -p $W/avxpos4; rsync -a --delete --exclude build --exclude results --exclude .git --exclude __pycache__ $R/opt-lib/fi/ $W/avxpos4/
( cd $W/avxpos4 && python3 scripts/build_prysm4.py --library-only ) > $N/logs/build_beacon-zd.log 2>&1 || { say "ERROR library build"; exit 1; }
bash $R/load-harness/src/build_harness.sh $W/avxpos4 $R/load-harness/src $R/load-harness/patches $W/out beacon >> $N/logs/build_beacon-zd.log 2>&1 || { say "ERROR beacon build"; exit 1; }
cp $W/out/beacon/prysm-beacon-chain-opt $N/i3/bin-opt/prysm-beacon-chain-opt
sha256sum $W/avxpos4/build/go/libavxpos4_vms8.a $N/i3/bin-opt/prysm-beacon-chain-opt | tee -a $N/logs/build_beacon-zd.log
ssh -o BatchMode=yes -o ConnectTimeout=20 $Z 'pgrep -af "[b]eacon-chain"' && { say "ERROR a beacon node is running on Zen 5"; exit 1; }
for i in $(seq 1 60); do l=$(cut -d" " -f1 /proc/loadavg); awk -v l=$l "BEGIN{exit !(l<1.0)}" && break; sleep 30; done
L=revision-t1-opt-zd-$(date -u +%Y%m%dT%H%M%SZ); say "T1 opt $L (load $(cut -d" " -f1 /proc/loadavg))"
cd $N/i3 && BACKEND=opt MATRIX_LABEL=$L bash run_t1.sh both > $N/logs/t1-opt-zd.log 2>&1
say "T1 rc=$?"; tail -4 $N/logs/t1-opt-zd.log
pgrep -af "[p]rysm-beacon-chain-opt" && say "WARNING T1 beacon still running"
say "T1 ZD DONE $L"
