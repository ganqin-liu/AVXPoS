use bls::{
    verify_signature_sets, AggregateSignature, FixedBytesExtended, Hash256, PublicKey, SecretKey,
    SignatureSet,
};
use std::borrow::Cow;
use std::hint::black_box;
use std::time::{Duration, Instant};

struct OwnedSignatureSet {
    signature: AggregateSignature,
    signing_keys: Vec<PublicKey>,
    message: Hash256,
}

impl OwnedSignatureSet {
    fn as_signature_set(&self) -> SignatureSet<'_> {
        SignatureSet::multiple_pubkeys(
            &self.signature,
            self.signing_keys.iter().map(Cow::Borrowed).collect(),
            self.message,
        )
    }
}

fn secret_from_u64(i: u64) -> SecretKey {
    let mut secret_bytes = [0; 32];
    secret_bytes[24..].copy_from_slice(&(i + 1).to_be_bytes());
    SecretKey::deserialize(&secret_bytes).expect("valid secret key")
}

fn make_sets(count: usize, signers_per_set: usize) -> Vec<OwnedSignatureSet> {
    (0..count)
        .map(|set_index| {
            let message = Hash256::from_low_u64_be((set_index + 1) as u64);
            let mut signature = AggregateSignature::infinity();
            let signing_keys = (0..signers_per_set)
                .map(|signer_index| {
                    let secret = secret_from_u64(signer_index as u64);
                    signature.add_assign(&secret.sign(message));
                    secret.public_key()
                })
                .collect();
            OwnedSignatureSet {
                signature,
                signing_keys,
                message,
            }
        })
        .collect()
}

fn verify_once(signature_sets: &[SignatureSet<'_>]) {
    assert!(black_box(verify_signature_sets(black_box(
        signature_sets.iter()
    ))));
}

fn main() {
    let signers_per_set = std::env::var("LIGHTHOUSE_BLS_BENCH_SIGNERS")
        .ok()
        .and_then(|value| value.parse().ok())
        .unwrap_or(1);
    let target_ms: u64 = std::env::var("LIGHTHOUSE_BLS_BENCH_MS")
        .ok()
        .and_then(|value| value.parse().ok())
        .unwrap_or(1500);
    let sizes = std::env::var("LIGHTHOUSE_BLS_BENCH_SIZES")
        .unwrap_or_else(|_| "1,2,4,8,16,32,64,128,256,512".into())
        .split(',')
        .map(|value| value.parse::<usize>().expect("positive integer batch size"))
        .collect::<Vec<_>>();

    #[cfg(feature = "avxpos")]
    let backend = "avxpos";
    #[cfg(not(feature = "avxpos"))]
    let backend = "blst";

    println!(
        "backend,batch_size,signers_per_set,iterations,total_ms,ns_per_batch,ns_per_signature"
    );
    for count in sizes {
        let owned_sets = make_sets(count, signers_per_set);
        let signature_sets = owned_sets
            .iter()
            .map(OwnedSignatureSet::as_signature_set)
            .collect::<Vec<_>>();

        for _ in 0..2 {
            verify_once(&signature_sets);
        }

        let calibration_start = Instant::now();
        verify_once(&signature_sets);
        let calibration = calibration_start.elapsed().max(Duration::from_nanos(1));
        let iterations = (Duration::from_millis(target_ms).as_nanos() / calibration.as_nanos())
            .clamp(3, 10_000) as usize;

        let start = Instant::now();
        for _ in 0..iterations {
            verify_once(&signature_sets);
        }
        let elapsed = start.elapsed();
        let ns_per_batch = elapsed.as_nanos() as f64 / iterations as f64;
        let ns_per_signature = ns_per_batch / count as f64;

        println!(
            "{backend},{count},{signers_per_set},{iterations},{:.3},{ns_per_batch:.1},{ns_per_signature:.1}",
            elapsed.as_secs_f64() * 1_000.0,
        );
    }
}
