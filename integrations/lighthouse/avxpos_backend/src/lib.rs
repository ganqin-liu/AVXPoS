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

extern "C" {
    fn avxpos_lighthouse_verify_multiple(
        sigs96: *const u8,
        pks48: *const u8,
        msgs32: *const u8,
        scalars64: *const u8,
        n: usize,
        dst: *const u8,
        dst_len: usize,
    ) -> i32;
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

    // SAFETY: all four inputs are arrays with fixed, ABI-documented strides;
    // their lengths are equal and their borrows remain live for the call.
    let result = unsafe {
        avxpos_lighthouse_verify_multiple(
            signatures.as_ptr().cast(),
            public_keys.as_ptr().cast(),
            messages.as_ptr().cast(),
            scalars.as_ptr().cast(),
            n,
            dst.as_ptr(),
            dst.len(),
        )
    };
    Some(result != 0)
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
}
