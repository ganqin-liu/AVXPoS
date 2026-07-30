//! Safe, feature-gated Rust boundary for AVXPoS.
//!
//! Lighthouse supplies one compressed signature, one aggregated compressed
//! public key, one 32-byte signing root, and one non-zero 64-bit random scalar
//! per `SignatureSet`. `None` means the host cannot execute this backend and
//! lets Lighthouse use its existing `blst` implementation.

const SIGNATURE_BYTES: usize = 96;
const PUBLIC_KEY_BYTES: usize = 48;
const MESSAGE_BYTES: usize = 32;
const SCALAR_BYTES: usize = 8;

use std::ffi::c_void;

extern "C" {
    fn avxpos_lighthouse_accumulate_range(
        sigs96: *const u8,
        pks48: *const u8,
        msgs32: *const u8,
        scalars64: *const u8,
        n: usize,
        dst: *const u8,
        dst_len: usize,
    ) -> *mut c_void;
    fn avxpos_lighthouse_merge_contexts(dst: *mut c_void, src: *mut c_void) -> i32;
    fn avxpos_lighthouse_finalverify(ctx: *mut c_void) -> i32;
    fn avxpos_lighthouse_free_context(ctx: *mut c_void);
}

struct PairingContext(*mut c_void);

// A context is owned by one worker until its thread returns. Merging happens
// only after all workers have joined.
unsafe impl Send for PairingContext {}

impl Drop for PairingContext {
    fn drop(&mut self) {
        // SAFETY: this wrapper uniquely owns the native allocation.
        unsafe { avxpos_lighthouse_free_context(self.0) }
    }
}

/// Returns whether this process can safely enter the AVXPoS native backend.
///
/// The check is deliberately at runtime: a Lighthouse binary built on an
/// AVX-512 host can still fall back to `blst` when deployed elsewhere.
#[inline]
pub fn available() -> bool {
    #[cfg(target_arch = "x86_64")]
    {
        std::is_x86_feature_detected!("avx512f")
            && std::is_x86_feature_detected!("avx512dq")
            && std::is_x86_feature_detected!("avx512bw")
            && std::is_x86_feature_detected!("avx512vl")
            && std::is_x86_feature_detected!("avx512ifma")
    }
    #[cfg(not(target_arch = "x86_64"))]
    {
        false
    }
}

/// Attempts randomized multiple aggregate verification.
///
/// `Some` contains the cryptographic result. `None` requests the caller's
/// portable fallback because AVXPoS is unavailable on this CPU.
pub fn verify_multiple(
    signatures: &[[u8; SIGNATURE_BYTES]],
    public_keys: &[[u8; PUBLIC_KEY_BYTES]],
    messages: &[[u8; MESSAGE_BYTES]],
    scalars: &[[u8; SCALAR_BYTES]],
    dst: &[u8],
) -> Option<bool> {
    if !available() {
        return None;
    }

    let n = signatures.len();
    if n == 0 || public_keys.len() != n || messages.len() != n || scalars.len() != n {
        return Some(false);
    }

    let hardware_threads = std::thread::available_parallelism()
        .map(usize::from)
        .unwrap_or(1);
    let max_workers = std::env::var("LIGHTHOUSE_AVXPOS_WORKERS")
        .ok()
        .and_then(|value| value.parse::<usize>().ok())
        .filter(|workers| *workers != 0)
        // Keep 1/2/4-wide native kernels intact for tiny batches. Starting
        // another worker for every item loses more to context/thread overhead
        // than it gains from parallelism on the measured Intel host.
        .unwrap_or_else(|| hardware_threads.min(n.div_ceil(4)))
        .min(n);
    let ranges = split_ranges(n, max_workers);

    let accumulate = |start: usize, end: usize| {
        let count = end - start;
        // SAFETY: the fixed-size slices have equal lengths, `start..end` is
        // within every slice, and scoped threads cannot outlive the borrows.
        let ptr = unsafe {
            avxpos_lighthouse_accumulate_range(
                signatures[start..].as_ptr().cast(),
                public_keys[start..].as_ptr().cast(),
                messages[start..].as_ptr().cast(),
                scalars[start..].as_ptr().cast(),
                count,
                dst.as_ptr(),
                dst.len(),
            )
        };
        (!ptr.is_null()).then_some(PairingContext(ptr))
    };

    let contexts = if ranges.len() == 1 {
        vec![accumulate(ranges[0].0, ranges[0].1)]
    } else {
        std::thread::scope(|scope| {
            ranges
                .iter()
                .map(|&(start, end)| scope.spawn(move || accumulate(start, end)))
                .collect::<Vec<_>>()
                .into_iter()
                .map(|handle| handle.join().ok().flatten())
                .collect::<Vec<_>>()
        })
    };
    let mut contexts = contexts.into_iter().collect::<Option<Vec<_>>>()?;
    let merged = contexts.remove(0);
    for context in contexts {
        // SAFETY: both contexts are committed, distinct, and exclusively
        // owned. The source remains live through the merge call.
        if unsafe { avxpos_lighthouse_merge_contexts(merged.0, context.0) } == 0 {
            return None;
        }
    }

    // SAFETY: `merged` is a committed context containing every input range.
    Some(unsafe { avxpos_lighthouse_finalverify(merged.0) } != 0)
}

fn rounded_range_size(target: usize) -> usize {
    match target {
        0 | 1 => 1,
        2 => 2,
        3..=4 => 4,
        5..=8 => 8,
        9..=12 => 12,
        13..=16 => 16,
        17..=24 => 24,
        _ => target.div_ceil(8) * 8,
    }
}

fn split_ranges(n: usize, max_workers: usize) -> Vec<(usize, usize)> {
    let target = n.div_ceil(max_workers.clamp(1, n));
    let range_size = rounded_range_size(target);
    (0..n)
        .step_by(range_size)
        .map(|start| (start, (start + range_size).min(n)))
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rejects_mismatched_shapes_when_available() {
        if available() {
            assert_eq!(
                verify_multiple(&[[0; 96]], &[], &[[0; 32]], &[[1; 8]], b"dst"),
                Some(false)
            );
        }
    }

    #[test]
    fn range_plan_uses_width_adaptive_chunks() {
        assert_eq!(split_ranges(3, 2), vec![(0, 2), (2, 3)]);
        assert_eq!(split_ranges(17, 4), vec![(0, 8), (8, 16), (16, 17)]);
        assert_eq!(
            split_ranges(128, 4),
            vec![(0, 32), (32, 64), (64, 96), (96, 128)]
        );
    }

    #[test]
    fn test_binary_links_the_blst_compatibility_symbols() {
        assert!(blst::min_pk::SecretKey::key_gen(&[42; 32], &[]).is_ok());
    }
}
