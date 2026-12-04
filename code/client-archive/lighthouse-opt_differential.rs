//! Differential test for the Lighthouse adapter (install as crypto/avxpos_backend/tests/opt_differential.rs).
//! Compares the Lighthouse adapter (affine public keys, sig_grpchk = 1 route) against blst's
//! verify_multiple_aggregate_signatures(.., pks_validate=false, .., sigs_groupcheck=true, .., 64)
//! for many widths, wrong-signature / wrong-message / non-subgroup-signature positions and
//! worker counts. A non-subgroup signature must not be accepted by the native path (it returns
//! None, so Lighthouse's own path, which rejects it, decides).
use blst::min_pk::{PublicKey, SecretKey, Signature};
use blst::{blst_scalar, BLST_ERROR};

const DST: &[u8] = b"BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_";
const WIDTHS: &[usize] = &[1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 13, 16, 17, 24, 25, 33, 40, 64, 65, 100];

fn xorshift(s: &mut u64) -> u64 {
    *s ^= *s << 13;
    *s ^= *s >> 7;
    *s ^= *s << 17;
    *s
}

struct Batch {
    sks: Vec<SecretKey>,
    pks: Vec<PublicKey>,
    msgs: Vec<[u8; 32]>,
    sigs: Vec<Signature>,
    scalars: Vec<[u8; 8]>,
}

fn make(n: usize, seed: u64) -> Batch {
    let mut s = seed | 1;
    let mut sks = Vec::new();
    let mut pks = Vec::new();
    let mut msgs = Vec::new();
    let mut sigs = Vec::new();
    let mut scalars = Vec::new();
    for _ in 0..n {
        let mut ikm = [0u8; 32];
        for c in ikm.chunks_mut(8) {
            c.copy_from_slice(&xorshift(&mut s).to_le_bytes());
        }
        let sk = SecretKey::key_gen(&ikm, &[]).unwrap();
        let mut m = [0u8; 32];
        for c in m.chunks_mut(8) {
            c.copy_from_slice(&xorshift(&mut s).to_le_bytes());
        }
        let mut r = xorshift(&mut s);
        if r == 0 {
            r = 1;
        }
        pks.push(sk.sk_to_pk());
        sigs.push(sk.sign(&m, DST, &[]));
        msgs.push(m);
        scalars.push(r.to_le_bytes());
        sks.push(sk);
    }
    Batch { sks, pks, msgs, sigs, scalars }
}

fn native(b: &Batch) -> Option<bool> {
    let sigs: Vec<[u8; 96]> = b.sigs.iter().map(|x| x.compress()).collect();
    let pks: Vec<avxpos_backend::PublicKeyAffine> = b.pks.iter().map(|x| *<&blst::blst_p1_affine>::from(x)).collect();
    avxpos_backend::verify_multiple(&sigs, &pks, &b.msgs, &b.scalars, DST)
}

fn reference(b: &Batch) -> bool {
    let msgs: Vec<&[u8]> = b.msgs.iter().map(|m| &m[..]).collect();
    let pks: Vec<&PublicKey> = b.pks.iter().collect();
    let sigs: Vec<&Signature> = b.sigs.iter().collect();
    let rands: Vec<blst_scalar> = b
        .scalars
        .iter()
        .map(|r| {
            let mut sc = blst_scalar::default();
            sc.b[..8].copy_from_slice(r);
            sc
        })
        .collect();
    Signature::verify_multiple_aggregate_signatures(&msgs, DST, &pks, false, &sigs, true, &rands, 64)
        == BLST_ERROR::BLST_SUCCESS
}

fn non_subgroup_signature(seed: u64) -> Signature {
    let mut s = seed.wrapping_mul(0x9e3779b97f4a7c15) | 1;
    loop {
        let mut bytes = [0u8; 96];
        for c in bytes.chunks_mut(8) {
            c.copy_from_slice(&xorshift(&mut s).to_le_bytes());
        }
        bytes[0] = 0x80 | (bytes[0] & 0x2f); // compressed, not infinity, both coordinates < p
        bytes[48] &= 0x0f;
        if let Ok(sig) = Signature::from_bytes(&bytes) {
            if !sig.subgroup_check() {
                return sig;
            }
        }
    }
}

fn positions(n: usize) -> Vec<usize> {
    let mut v = vec![0, n / 2, n - 1];
    v.sort();
    v.dedup();
    v
}

fn run_all(workers: &str) -> (usize, usize) {
    std::env::set_var("LIGHTHOUSE_AVXPOS_WORKERS", workers);
    let mut pos_cases = 0;
    let mut neg_cases = 0;
    for (i, &n) in WIDTHS.iter().enumerate() {
        let b = make(n, 0x9e3779b97f4a7c15 ^ (i as u64 + 1) * 0x1234567);
        assert_eq!(native(&b), Some(true), "valid batch n={n} workers={workers}");
        assert!(reference(&b));
        pos_cases += 1;
        for p in positions(n) {
            // wrong signature: signed by another key over the right message
            let mut bad = make(n, 0xabcdef ^ (i as u64 + 7) * 0x7777);
            bad.pks = b.pks.clone();
            bad.msgs = b.msgs.clone();
            bad.sigs = b.sigs.clone();
            bad.scalars = b.scalars.clone();
            let other = SecretKey::key_gen(&[p as u8 + 1; 32], &[]).unwrap();
            bad.sigs[p] = other.sign(&bad.msgs[p], DST, &[]);
            assert_eq!(native(&bad), Some(false), "wrong sig n={n} pos={p} workers={workers}");
            assert!(!reference(&bad));
            neg_cases += 1;
            // wrong message: flip one byte
            let mut bad2 = make(1, 1);
            bad2.pks = b.pks.clone();
            bad2.msgs = b.msgs.clone();
            bad2.sigs = b.sigs.clone();
            bad2.scalars = b.scalars.clone();
            bad2.msgs[p][31] ^= 0x5a;
            assert_eq!(native(&bad2), Some(false), "wrong msg n={n} pos={p} workers={workers}");
            assert!(!reference(&bad2));
            neg_cases += 1;
            // signature from the right key over the wrong message (valid G2 point)
            let mut bad3 = make(1, 2);
            bad3.pks = b.pks.clone();
            bad3.msgs = b.msgs.clone();
            bad3.sigs = b.sigs.clone();
            bad3.scalars = b.scalars.clone();
            let mut m = b.msgs[p];
            m[0] ^= 1;
            bad3.sigs[p] = b.sks[p].sign(&m, DST, &[]);
            assert_eq!(native(&bad3), Some(false), "sig over other msg n={n} pos={p} workers={workers}");
            assert!(!reference(&bad3));
            neg_cases += 1;
            // on-curve signature outside the G2 subgroup
            let mut bad4 = make(1, 3);
            bad4.pks = b.pks.clone();
            bad4.msgs = b.msgs.clone();
            bad4.sigs = b.sigs.clone();
            bad4.scalars = b.scalars.clone();
            bad4.sigs[p] = non_subgroup_signature((n * 131 + p) as u64 + 1);
            assert_ne!(native(&bad4), Some(true), "non-subgroup sig n={n} pos={p} workers={workers}");
            assert!(!reference(&bad4));
            neg_cases += 1;
        }
    }
    (pos_cases, neg_cases)
}

#[test]
fn differential_against_blst_sigs_groupcheck_true() {
    assert!(avxpos_backend::available(), "needs AVX-512 IFMA host");
    let mut total = (0, 0);
    for w in ["1", "2", "4"] {
        let (p, n) = run_all(w);
        total.0 += p;
        total.1 += n;
        eprintln!("workers={w}: {p} valid batches accepted, {n} invalid batches rejected (all agree with blst)");
    }
    eprintln!("TOTAL valid={} invalid={}", total.0, total.1);
}
