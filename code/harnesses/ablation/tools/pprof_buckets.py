#!/usr/bin/env python3
"""Bucket a Go CPU profile of one VMS benchmark into stages.

Usage: pprof_buckets.py BIN PROFILE --ops N [--label L] [--json OUT] [--traces TXT]
  BIN/PROFILE : the test ELF and its -test.cpuprofile output
  --ops       : timed iterations of the profiled sub-benchmark (from its log line)
  --traces    : use an existing `go tool pprof -traces` dump instead of running it

Go's SIGPROF sampler attributes time spent inside C to the Go frame that made
the cgo call (leaf runtime.cgocall, then _Cfunc_<name>), because no cgo
traceback symbolizer is registered.  So every sample is either C execution of a
named native entry point, cgo transition work, or a Go-side stage.  Priority
(first rule that matches wins):
  setup (fixture keygen/sign, excluded from the percentages)
  -> cgo (innermost _Cfunc_ frame; C exec if the leaf is runtime.cgocall/asmcgocall)
  -> random scalars -> range plan -> scheduler/GC (leaf-first) -> adapter
     orchestration -> adapter buffer construction -> blst binding glue -> other.
CPU shares are not wall-clock shares when workers run in parallel.
"""
import argparse
import json
import re
import subprocess
import sys
from collections import defaultdict

UNIT = {"ns": 1e-9, "us": 1e-6, "µs": 1e-6, "ms": 1e-3, "s": 1.0, "m": 60.0, "h": 3600.0, "hrs": 3600.0, "": 1e-9}
CFUNC = re.compile(r"\._Cfunc_(\w+)$")
CNAME = [
    (r"^opt_accumulate$|^avx_pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_range_ctx$",
     "C range kernel: decompress+subgroup+hash+scalar-mul+Miller"),
    (r"^avx_pairing_new_ctx$", "C context alloc+init"),
    (r"^avx_pairing_free_ctx$", "C context free"),
    (r"^opt_commit$|^avx_pairing_commit_ctx$", "C context commit"),
    (r"^avx_pairing_merge_committed_ctx$", "C context merge"),
    (r"^opt_finalverify$|^avx_pairing_finalverify_ctx$", "C final verify: signature Miller + final exp"),
    (r"^blst_p2_uncompress$|^blst_p2_deserialize$|uncompress", "C blst decompress"),
    (r"^blst_pairing_chk_n_mul_n_aggr_pk_in_g1$|^blst_pairing_mul_n_aggregate", "C blst per-item aggregate (+buffered Miller)"),
    (r"^blst_pairing_commit$", "C blst commit (Miller of buffered pairs)"),
    (r"^blst_pairing_merge$", "C blst context merge"),
    (r"^blst_pairing_finalverify$|^blst_pairing_final_verify$", "C blst final verify"),
    (r"^blst_pairing_init$|^blst_pairing_sizeof$", "C blst context init"),
    (r"^avx_cgo_noop$", "C no-op"),
]
SETUP = re.compile(r"(RandKey|SecretKeyFromBytes|SecretKey\)\.(Sign|PublicKey)|makeBackend4Fixture|AggregateSignatures"
                   r"|Signature\)\.Marshal|P2Aggregate\)|KeyGen|P2Affine\)\.Sign|bls12SecretKey)")
RAND = re.compile(r"(^crypto/rand\.|prysm/v\d+/crypto/rand\.|^math/rand\.|internal/syscall/unix\.GetRandom|vgetrandom)")
PLAN = re.compile(r"(chooseMAVBatchWorkers|splitMAVBatchRanges|batchAwareMAVWorkers|^os\.Getenv$|^syscall\.Getenv$)")
IDLE = re.compile(r"^runtime\.(findRunnable|findrunnable|stealWork|runqgrab|netpoll|futexsleep|notesleep|notetsleep\w*|mPark"
                  r"|stopm|usleep|osyield|checkTimers|pollWork|futex|schedule)$")
ACTIVE = re.compile(r"^runtime\.(newproc|newproc1|gopark|goready|ready|chansend1?|chanrecv[12]?|closechan|selectgo|Gosched"
                    r"|gosched_m|goschedImpl|semacquire1?|semrelease1?|wakep|startm|handoffp|runqput|runqget|globrunqget"
                    r"|mcall|park_m|goexit0|goexit1|gdestroy|newm|resetspinning|lock2|unlock2|execute|casgstatus"
                    r"|futexwakeup|notewakeup|entersyscall|exitsyscall|exitsyscallfast|reentersyscall)$|^sync\.\(\*(WaitGroup|Mutex)\)")
GC = re.compile(r"^runtime\.(gcBgMarkWorker|gcDrain\w*|scanobject|scanblock|markroot\w*|greyobject|findObject|gcAssistAlloc1?"
                r"|bgsweep|sweepone|bgscavenge|mallocgc\w*|memclrNoHeapPointers|wbBufFlush\w*|gcWriteBarrier\w*|nextFreeFast"
                r"|\(\*(mcache|mheap|mspan|mcentral|gcWork)\)\..*)$")
ADAPTER = re.compile(r"/crypto/bls/blst/avxbridge\.")
BUFFER = re.compile(r"blst\.multipleVerifyWithAVXMinPk")
BLSTGLUE = re.compile(r"(blst\.VerifyMultipleSignatures$|BatchUncompress|bindings/go\.multipleAggregateVerifyPkInG1"
                      r"|bindings/go\.PairingCtx|bindings/go\.\(\*P2Affine\)\.MultipleAggregateVerify|bindings/go\.\(\*Pairing)")
CGOLEAF = re.compile(r"^runtime\.(cgocall|asmcgocall)(\.abi0)?$")


def traces(binary, profile):
    return subprocess.run(["/usr/local/go/bin/go", "tool", "pprof", "-traces", binary, profile],
                          check=True, capture_output=True, text=True).stdout


def parse(text):
    """Yield (seconds, [frames leaf->root]) from `go tool pprof -traces` output."""
    val, frames = None, []
    head = re.compile(r"^\s*([\d.]+)\s*(ns|us|µs|ms|s|m|h|hrs)?\s{2,}(\S.*?)\s*$")
    for line in text.splitlines():
        if line.startswith("-----------+"):
            if val is not None:
                yield val, frames
            val, frames = None, []
            continue
        if val is None:
            m = head.match(line)
            if m:
                val = float(m[1]) * UNIT[m[2] or ""]
                frames = [m[3]]
            continue
        f = line.strip()
        if f and not re.match(r"^\w+:", f):
            frames.append(f.replace(" (inline)", ""))
    if val is not None:
        yield val, frames


def classify(frames):
    clean = [f.replace(" (inline)", "").strip() for f in frames]
    if any(SETUP.search(f) for f in clean):
        return "setup (excluded)"
    for f in clean:  # leaf-most _Cfunc_ frame
        m = CFUNC.search(f)
        if m:
            name = m[1]
            label = next((lab for pat, lab in CNAME if re.search(pat, name)), f"C other: {name}")
            return label if CGOLEAF.match(clean[0]) else f"cgo transition around {name}"
    if any(RAND.search(f) for f in clean):
        return "Go random scalar generation"
    if any(PLAN.search(f) for f in clean):
        return "Go range plan (worker count, split, env)"
    for f in clean:  # leaf-first runtime categories
        if IDLE.match(f):
            return "Go scheduler: idle/spinning Ps"
        if ACTIVE.match(f):
            return "Go scheduler: goroutine create/park/wake, channels, syscall entry"
        if GC.match(f):
            return "Go allocation + GC"
    if any(ADAPTER.search(f) for f in clean):
        return "Go adapter orchestration (ranges, ctx wrappers, merge tree)"
    if any(BUFFER.search(f) for f in clean):
        return "Go adapter buffer construction (copy sigs/pks, pools)"
    if any(BLSTGLUE.search(f) for f in clean):
        return "Go blst-binding glue"
    return "Go other (harness, runtime misc)"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("binary"); ap.add_argument("profile")
    ap.add_argument("--ops", type=float, required=True); ap.add_argument("--label", default="")
    ap.add_argument("--json"); ap.add_argument("--traces")
    a = ap.parse_args()
    text = open(a.traces).read() if a.traces else traces(a.binary, a.profile)
    buckets, total = defaultdict(float), 0.0
    for sec, frames in parse(text):
        total += sec
        buckets[classify(frames)] += sec
    m = re.search(r"Total samples = ([\d.]+)(ns|us|µs|ms|s|m|h)", text)
    if m:
        hdr = float(m[1]) * UNIT[m[2]]
        if hdr and abs(hdr - total) / hdr > 0.01:
            print(f"WARNING: parsed {total:.3f}s but profile header says {hdr:.3f}s; check -traces format", file=sys.stderr)
    setup = buckets.get("setup (excluded)", 0.0)
    timed = total - setup
    rows = sorted(((k, v) for k, v in buckets.items() if k != "setup (excluded)"), key=lambda kv: -kv[1])
    print(f"## {a.label or a.profile}: CPU profile buckets (ops={a.ops:.0f}, sampled CPU={total:.2f}s, setup excluded={setup:.2f}s)\n")
    print("| bucket | CPU s | share of timed CPU | CPU us per VMS call |")
    print("|---|---:|---:|---:|")
    for k, v in rows:
        print(f"| {k} | {v:.3f} | {100*v/timed if timed else 0:.1f}% | {1e6*v/a.ops:.1f} |")
    print(f"| total timed | {timed:.3f} | 100% | {1e6*timed/a.ops:.1f} |\n")
    if a.json:
        json.dump(dict(label=a.label, ops=a.ops, sampled_cpu_s=total, setup_s=setup,
                       buckets={k: v for k, v in rows}), open(a.json, "w"), indent=1)
    if timed <= 0:
        sys.exit("no timed samples")


if __name__ == "__main__":
    main()
