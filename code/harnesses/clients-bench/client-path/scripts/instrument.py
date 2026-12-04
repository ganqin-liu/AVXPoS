#!/usr/bin/env python3
"""Add (or, with --remove, restore from backups) TEMPORARY env-gated AVXPOS_TRACE debug code.

The trace is printed only when AVXPOS_TRACE=1. It is debug code for the client-path validation
run and is removed afterwards (restore from the pre-instrumentation backups, then diff check).
"""
import shutil
import sys

TREE = "$WORK/clients-bench-r52/src/grandine"
BK = "$WORK/grandine/client-path/pre-instrumentation"
SIG = f"{TREE}/bls/bls-blst/src/signature.rs"
LIB = f"{TREE}/bls/avxpos_backend/src/lib.rs"

if "--remove" in sys.argv:
    shutil.copyfile(f"{BK}/signature.rs.orig", SIG)
    shutil.copyfile(f"{BK}/avxpos_backend_lib.rs.orig", LIB)
    print("restored")
    sys.exit(0)

sig = open(SIG).read()

old_branch = """        #[cfg(feature = "avxpos")]
        if let Some(valid) = avxpos_multi_verify(&messages, &signatures, &public_keys, &randoms) {
            return valid;
        }
"""
new_branch = """        // AVXPOS_TRACE-DEBUG-BEGIN (temporary, removed after the client-path run)
        let avxpos_trace = std::env::var_os("AVXPOS_TRACE").is_some_and(|value| value == "1");
        let avxpos_trace_seq = if avxpos_trace {
            static CALLS: core::sync::atomic::AtomicUsize = core::sync::atomic::AtomicUsize::new(0);
            CALLS.fetch_add(1, core::sync::atomic::Ordering::Relaxed) + 1
        } else {
            0
        };
        // AVXPOS_TRACE-DEBUG-END

        #[cfg(feature = "avxpos")]
        {
            let native = avxpos_multi_verify(&messages, &signatures, &public_keys, &randoms);
            // AVXPOS_TRACE-DEBUG-BEGIN
            if avxpos_trace {
                let blst_reference = RawSignature::verify_multiple_aggregate_signatures(
                    messages.as_slice(),
                    DOMAIN_SEPARATION_TAG,
                    public_keys.as_slice(),
                    false,
                    signatures.as_slice(),
                    true,
                    randoms.as_slice(),
                    MULTI_VERIFY_RANDOM_BITS,
                ) == BLST_ERROR::BLST_SUCCESS;
                eprintln!(
                    "AVXPOS_TRACE call={avxpos_trace_seq} n={} path={} native={native:?} blst_reference={blst_reference} agree={}",
                    messages.len(),
                    if native.is_some() { "avxpos-native" } else { "blst-fallback" },
                    native.is_none_or(|valid| valid == blst_reference),
                );
            }
            // AVXPOS_TRACE-DEBUG-END
            if let Some(valid) = native {
                return valid;
            }
        }
"""
assert sig.count(old_branch) == 1, "avxpos branch not found"
sig = sig.replace(old_branch, new_branch)

old_tail = """            MULTI_VERIFY_RANDOM_BITS,
        );

        result == BLST_ERROR::BLST_SUCCESS
    }
}
"""
new_tail = """            MULTI_VERIFY_RANDOM_BITS,
        );

        // AVXPOS_TRACE-DEBUG-BEGIN
        if avxpos_trace {
            eprintln!(
                "AVXPOS_TRACE call={avxpos_trace_seq} n={} path=blst verdict={}",
                messages.len(),
                result == BLST_ERROR::BLST_SUCCESS,
            );
        }
        // AVXPOS_TRACE-DEBUG-END

        result == BLST_ERROR::BLST_SUCCESS
    }
}
"""
assert sig.count(old_tail) == 1, "blst tail not found"
sig = sig.replace(old_tail, new_tail)
open(SIG, "w").write(sig)

lib = open(LIB).read()
old_rej = """    if rejected {
        // A signature outside G2"""
new_rej = """    // AVXPOS_TRACE-DEBUG-BEGIN (temporary)
    if std::env::var_os("AVXPOS_TRACE").is_some_and(|value| value == "1") {
        eprintln!(
            "AVXPOS_TRACE   bridge: n={n} ranges={:?} committed={} subgroup_rejected={rejected} unavailable={unavailable}",
            ranges,
            contexts.len(),
        );
    }
    // AVXPOS_TRACE-DEBUG-END
    if rejected {
        // A signature outside G2"""
assert lib.count(old_rej) == 1, "rejected branch not found"
lib = lib.replace(old_rej, new_rej)
open(LIB, "w").write(lib)
print("instrumented")
