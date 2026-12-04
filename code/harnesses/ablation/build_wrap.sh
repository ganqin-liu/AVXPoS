#!/usr/bin/env bash
# build_wrap.sh -- build the link-time ablation ELFs for DESIGN.md arms 2p/4
# and the stage-timing ELF for part (B).  NO SOURCE EDITS: the Prysm package
# is compiled from the unmodified revision tree (revision-20261112/opt-lib/fi) with
# the verified native archive; only wrap/ablwrap.c (outside every source tree)
# is added at link time through GNU ld --wrap.
#
# Outputs (only under ablation/build):
#   prysm-blst-ablwrap.test        production tags, wraps avxpos4_vms8_{accumulate,commit,finalverify}
#   prysm-blst-ablwrap-trace.test  same, -tags opttest (route counters) for the correctness gate
#   prysm-blst-stagewrap.test      production tags, outer + 38 stage symbols, ABL_STAGE_TIMING=1
#   build-wrap.json                commands, environment, hashes, nm checks
# CPU heavy (Go compile + link, ~3-8 min): run only when no benchmark is active.
# Not run by the design agent; first execution must be checked by its operator.
set -euo pipefail
A=$WORK/ablation
B=$A/build
ROOT=$LIBRARY
PRYSM=$ROOT/integration/prysm
ARCHIVE=$ROOT/build/go/libavxpos4_vms8.a
EXPECT_ARCHIVE=83e1e0fe4cdd228eaef6dd89ab8c8c8d133fcea73c550cd5c9d9cf00c91fe6fd
EXPECT_PROFILE=ae36db1349415cd9116da14af99b63912a2961515b9480d4259cc56e1b69b511
GCC=/opt/gcc-13.3/bin/gcc
mkdir -p "$B"
exec > >(tee -a "$B/build_wrap.log") 2>&1
echo "=== build_wrap start $(date -Is) host=$(hostname) load=$(cut -d' ' -f1-3 /proc/loadavg)"

fail() { echo "FATAL: $*"; exit 2; }

# --- 0. preconditions: the revision library is exactly the one behind exp1-rev ---
digest=$(sha256sum "$ARCHIVE" | cut -d' ' -f1)
[ "$digest" = "$EXPECT_ARCHIVE" ] || fail "native archive $digest != $EXPECT_ARCHIVE (opt-lib changed: re-plan, do not mix)"
profile=$(python3 -I -c "import json,sys;print(json.load(open(sys.argv[1]))['profile_sha256'])" "$ROOT/build/go/native-profile.json")
[ "$profile" = "$EXPECT_PROFILE" ] || fail "native profile $profile != $EXPECT_PROFILE"
newer=$(find "$ROOT/src" "$ROOT/include" "$ROOT/integration/src" "$ROOT/integration/bindings" "$PRYSM/crypto/bls" \
        -type f -newer "$ROOT/build/go/native-profile.json" 2>/dev/null | head -5)
[ -z "$newer" ] || fail "sources changed after the verified build: $newer"
pgrep -f '[p]rysm-[^ ]*\.test|[p]b_r5|[s]ignature_set_bench|[m]ulti_verify_bench' >/dev/null && \
  echo "WARNING: a benchmark process is running; this build will perturb it (abort with Ctrl-C if needed)"

# --- 1. wrapper objects -------------------------------------------------------
CF=(-std=gnu11 -O2 -fPIC -Wall -Wextra -Werror -I"$ROOT/integration/bindings" -I"$ROOT/include" -I"$ROOT/src")
"$GCC" "${CF[@]}" -DABL_STAGE_TIMING=0 -c "$A/wrap/ablwrap.c" -o "$B/ablwrap.o"
"$GCC" "${CF[@]}" -DABL_STAGE_TIMING=1 -c "$A/wrap/ablwrap.c" -o "$B/ablwrap_timing.o"

# --- 2. Go test ELFs (environment identical to scripts/build_prysm4.py) ------
run_go() {
  env -i HOME="$HOME" USER="${USER:-user}" PATH=/usr/local/go/bin:/opt/gcc-13.3/bin:/usr/bin:/bin \
    GOTOOLCHAIN=local GOENV=off GOFLAGS= GOAMD64=v1 GOOS=linux GOARCH=amd64 GOEXPERIMENT= \
    CGO_ENABLED=1 CC="$GCC" CGO_CFLAGS='-O2 -g -D__BLST_PORTABLE__' \
    CGO_CFLAGS_ALLOW='(-m(bmi2|adx|avx512(f|dq|bw|vl|ifma))|-mtune=native|-z|noexecstack|-fwrapv)' \
    sh -c 'cd "$0" && exec go test "$@"' "$PRYSM" "$@"
}
wrapflags() { local f=""; while read -r s; do [ -n "$s" ] && f="$f -Wl,--wrap=$s"; done < "$1"; printf '%s' "$f"; }
OUTER=$(wrapflags "$A/wrap/outer_symbols.txt")
STAGES=$(wrapflags "$A/wrap/stage_symbols.txt")
MARK="-Wl,--defsym,avxpos4_archive_${digest}=0"
# The archive is listed again after the wrapper object: Go places cgo LDFLAGS
# (the first archive occurrence) before -extldflags, so __real_* references
# from the wrapper must be able to pull archive members on a second scan.
LD_X="-linkmode=external \"-extldflags=${MARK}${OUTER} $B/ablwrap.o $ARCHIVE\""
LD_S="-linkmode=external \"-extldflags=${MARK}${OUTER}${STAGES} $B/ablwrap_timing.o $ARCHIVE\""
echo "LD_X=$LD_X"; echo "LD_S=$LD_S"
run_go "-ldflags=$LD_X" -c -o "$B/prysm-blst-ablwrap.test" ./crypto/bls/blst
run_go -tags opttest "-ldflags=$LD_X" -c -o "$B/prysm-blst-ablwrap-trace.test" ./crypto/bls/blst
run_go "-ldflags=$LD_S" -c -o "$B/prysm-blst-stagewrap.test" ./crypto/bls/blst

# --- 3. link verification -----------------------------------------------------
nouter=$(wc -l < "$A/wrap/outer_symbols.txt"); nstage=$(wc -l < "$A/wrap/stage_symbols.txt")
check_bin() {  # check_bin <elf> <expected __wrap_ count>
  local bin=$1 want=$2 got
  nm --defined-only "$bin" | grep -c " avxpos4_archive_${digest}\$" >/dev/null || fail "$bin: archive marker missing"
  got=$(nm --defined-only "$bin" | grep -c ' [Tt] __wrap_' || true)
  [ "$got" = "$want" ] || fail "$bin: $got __wrap_ symbols, expected $want"
  nm --defined-only "$bin" | grep -c ' [Tt] avxpos4_vms8_accumulate$' >/dev/null || fail "$bin: real accumulate missing"
  echo "ok $bin wraps=$got"
}
check_bin "$B/prysm-blst-ablwrap.test" "$nouter"
check_bin "$B/prysm-blst-ablwrap-trace.test" "$nouter"
check_bin "$B/prysm-blst-stagewrap.test" $((nouter + nstage))
digest2=$(sha256sum "$ARCHIVE" | cut -d' ' -f1)
[ "$digest2" = "$digest" ] || fail "archive changed during the build"

# --- 4. build record ----------------------------------------------------------
srchash=$(cd "$PRYSM/crypto/bls" && find . -type f \( -name '*.go' -o -name '*.c' -o -name '*.h' \) | LC_ALL=C sort | xargs sha256sum | sha256sum | cut -d' ' -f1)
python3 -I - "$B" "$digest" "$profile" "$srchash" "$LD_X" "$LD_S" <<'PY'
import hashlib, json, subprocess, sys, datetime
from pathlib import Path
b, digest, profile, srchash, ldx, lds = sys.argv[1:]
B = Path(b); A = B.parent
sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()
rec = dict(
    created=datetime.datetime.now().astimezone().isoformat(),
    purpose='AVXPoS same-adapter ablation (arms 2p/4) and stage timing; link-time --wrap, no source edits',
    native_archive='$LIBRARY/build/go/libavxpos4_vms8.a', native_archive_sha256=digest,
    native_profile_sha256=profile, prysm_crypto_bls_tree_sha256=srchash,
    go_env=dict(GOTOOLCHAIN='local', GOENV='off', GOAMD64='v1', CGO_CFLAGS='-O2 -g -D__BLST_PORTABLE__', CC='/opt/gcc-13.3/bin/gcc'),
    ldflags=dict(ablwrap=ldx, stagewrap=lds),
    go_version=subprocess.check_output(['/usr/local/go/bin/go', 'version'], text=True).strip(),
    gcc_version=subprocess.check_output(['/opt/gcc-13.3/bin/gcc', '--version'], text=True).splitlines()[0],
    wrapper_source_sha256=sha(A / 'wrap/ablwrap.c'),
    symbol_lists={n: sha(A / 'wrap' / n) for n in ('outer_symbols.txt', 'stage_symbols.txt')},
    objects={n: sha(B / n) for n in ('ablwrap.o', 'ablwrap_timing.o')},
    binaries={n: sha(B / n) for n in ('prysm-blst-ablwrap.test', 'prysm-blst-ablwrap-trace.test', 'prysm-blst-stagewrap.test')},
)
(B / 'build-wrap.json').write_text(json.dumps(rec, indent=2) + '\n')
print(json.dumps(rec['binaries'], indent=1))
PY
echo "=== build_wrap done $(date -Is)"
