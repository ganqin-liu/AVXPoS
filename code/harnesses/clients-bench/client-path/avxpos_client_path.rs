//! AVXPoS client-path validation for Grandine 2.0.6 (correctness only, no timing).
//!
//! TEMPORARY integration test: it is copied to `factory/tests/avxpos_client_path.rs` only for the
//! validation run and removed afterwards; it is NOT part of the integration patch.
//!
//! Everything below goes through Grandine's own client code:
//!   * `transition_functions::combined::untrusted_state_transition` (the state transition Grandine
//!     uses for untrusted blocks: `MultiVerifier` collects the block signature, RANDAO reveal,
//!     attestations, sync aggregate, ... and `MultiVerifier::finish` calls
//!     `bls::Signature::multi_verify`, i.e. the AVXPoS branch when `bls/avxpos` is enabled);
//!   * blocks are produced and signed locally by Grandine's `factory` crate with the interop keys
//!     (`full_blocks_up_to_epoch`: every block carries the previous slot's attestations from all
//!     committees and, from Altair on, a full sync aggregate);
//!   * a gossip-attestation batch built exactly like
//!     `attestation_verifier::AttestationVerifier::verify_attestation_batch_signatures`
//!     (`attestation_batch_triples` is private, so its body is mirrored here with the same public
//!     helper calls: `get_indexed_attestation` + `predicates::validate_constructed_indexed_attestation`
//!     into a `Triple`, then `MultiVerifier::extend` + `finish`).
//!
//! Negative cases: each tampered block is re-built with a correct state root and a correct proposer
//! signature (via Grandine's own block processing with `NullVerifier`), and the test asserts both
//!   (1) the control: the same block passes the state transition with `NullVerifier` and its
//!       state root matches, so the block is valid in every respect except the tampered signature;
//!   (2) the client path: `untrusted_state_transition` rejects it with
//!       "collection of multiple signatures is invalid" (`Error::SignatureInvalid(SignatureKind::Multi)`).

use std::sync::Arc;

use bls::{
    Signature, SignatureBytes,
    traits::{SecretKey as _, SignatureBytes as _},
};
use helper_functions::{
    electra as electra_helpers,
    error::SignatureKind,
    misc, phase0 as phase0_helpers, predicates,
    signing::{RandaoEpoch, SignForSingleFork as _},
    slot_report::NullSlotReport,
    verifier::{MultiVerifier, Triple, Verifier as _},
};
use pubkey_cache::PubkeyCache;
use ssz::SszHash as _;
use std_ext::ArcExt as _;
use transition_functions::combined;
use types::{
    combined::{Attestation, BeaconBlock, BeaconState, SignedBeaconBlock},
    config::Config,
    nonstandard::Phase,
    phase0::primitives::H256,
    preset::Minimal,
    traits::{BeaconBlock as _, SignedBeaconBlock as _},
};

type P = Minimal;

// Blocks for slots 1..=16 (two epochs of the minimal preset; slot 16 crosses an epoch boundary).
const END_EPOCH: u64 = 2;

const MULTI_INVALID: &str = "collection of multiple signatures is invalid";

struct Chain {
    phase: Phase,
    config: Config,
    pubkey_cache: PubkeyCache,
    blocks: Vec<Arc<SignedBeaconBlock<P>>>,
    // `pre_states[i]` is the state before `blocks[i]`; the last element is the head state.
    pre_states: Vec<BeaconState<P>>,
}

fn marker(text: impl AsRef<str>) {
    eprintln!("CLIENT_PATH {}", text.as_ref());
}

impl Chain {
    // Builds the chain with `factory` and replays it through `untrusted_state_transition`.
    fn build_and_replay(phase: Phase) -> Self {
        let config = Config::minimal().start_and_stay_in(phase);
        let pubkey_cache = PubkeyCache::default();

        marker(format!("[{phase}] factory: genesis + blocks up to epoch {END_EPOCH}"));
        let (genesis_state, _) = factory::min_genesis_state::<P>(&config, &pubkey_cache)
            .expect("genesis state should be constructed");
        assert_eq!(genesis_state.phase(), phase);

        let blocks = factory::full_blocks_up_to_epoch(
            &config,
            &pubkey_cache,
            genesis_state.clone_arc(),
            END_EPOCH,
        )
        .expect("blocks should be constructed");

        marker(format!(
            "[{phase}] replay: {} blocks through untrusted_state_transition",
            blocks.len()
        ));

        let mut state = genesis_state.as_ref().clone();
        let mut pre_states = Vec::with_capacity(blocks.len() + 1);

        for block in &blocks {
            pre_states.push(state.clone());
            marker(format!(
                "[{phase}] replay block slot={} attestations={}",
                block.message().slot(),
                attestation_count(&block.as_ref().clone().split().0),
            ));
            combined::untrusted_state_transition(&config, &pubkey_cache, &mut state, block)
                .unwrap_or_else(|error| {
                    panic!("[{phase}] valid block at slot {} rejected: {error:#}", block.message().slot())
                });
            assert_eq!(state.hash_tree_root(), block.message().state_root());
        }

        pre_states.push(state);

        marker(format!("[{phase}] replay ok: {} blocks accepted", blocks.len()));

        Self {
            phase,
            config,
            pubkey_cache,
            blocks,
            pre_states,
        }
    }

    // Re-builds `blocks[index]` after `mutate`, with a correct state root and proposer signature.
    fn rebuild(&self, index: usize, mutate: impl FnOnce(&mut BeaconBlock<P>)) -> SignedBeaconBlock<P> {
        let (mut message, _) = self.blocks[index].as_ref().clone().split();
        mutate(&mut message);

        let mut post_state = self.pre_states[index].clone();
        combined::process_slots(&self.config, &self.pubkey_cache, &mut post_state, message.slot())
            .expect("slot processing should succeed");
        combined::process_trusted_block(
            &self.config,
            &self.pubkey_cache,
            &mut post_state,
            &message,
            NullSlotReport,
        )
        .expect("tampered block should still be valid apart from signatures");

        let message = message.with_state_root(post_state.hash_tree_root());
        let secret_key = interop::secret_key(message.proposer_index());
        let signature = message.sign(&self.config, &post_state, &secret_key).into();

        message.with_signature(signature)
    }

    // (1) control with `NullVerifier`, (2) client path must reject with `SignatureInvalid(Multi)`.
    fn expect_rejected(&self, index: usize, case: &str, block: &SignedBeaconBlock<P>) {
        let phase = self.phase;
        let slot = block.message().slot();

        let mut control_state = self.pre_states[index].clone();
        combined::trusted_state_transition(&self.config, &self.pubkey_cache, &mut control_state, block)
            .unwrap_or_else(|error| panic!("[{phase}] {case}: control (NullVerifier) failed: {error:#}"));
        assert_eq!(
            control_state.hash_tree_root(),
            block.message().state_root(),
            "[{phase}] {case}: control state root mismatch",
        );

        marker(format!("[{phase}] negative case {case} (slot {slot}): untrusted_state_transition"));
        let mut state = self.pre_states[index].clone();
        let error = combined::untrusted_state_transition(&self.config, &self.pubkey_cache, &mut state, block)
            .expect_err("tampered block must be rejected");
        let rendered = format!("{error:#}");
        assert!(
            error.chain().any(|cause| cause.to_string() == MULTI_INVALID),
            "[{phase}] {case}: unexpected error: {rendered}",
        );
        marker(format!("[{phase}] negative case {case} rejected: {rendered}"));
    }
}

fn attestation_count(block: &BeaconBlock<P>) -> usize {
    macro_rules! count {
        ($($variant:ident),*) => {
            match block {
                $(BeaconBlock::$variant(block) => block.body.attestations.len(),)*
            }
        };
    }
    count!(Phase0, Altair, Bellatrix, Capella, Deneb, Electra, Fulu, Gloas)
}

fn set_randao_reveal(block: &mut BeaconBlock<P>, value: SignatureBytes) {
    macro_rules! set {
        ($($variant:ident),*) => {
            match block {
                $(BeaconBlock::$variant(block) => block.body.randao_reveal = value,)*
            }
        };
    }
    set!(Phase0, Altair, Bellatrix, Capella, Deneb, Electra, Fulu, Gloas)
}

fn set_first_attestation_signature(block: &mut BeaconBlock<P>, value: SignatureBytes) {
    macro_rules! set {
        ($($variant:ident),*) => {
            match block {
                $(BeaconBlock::$variant(block) => {
                    let attestation = block
                        .body
                        .attestations
                        .first_mut()
                        .expect("block should contain attestations");
                    assert_ne!(attestation.signature, value);
                    attestation.signature = value;
                })*
            }
        };
    }
    set!(Phase0, Altair, Bellatrix, Capella, Deneb, Electra, Fulu, Gloas)
}

fn set_sync_committee_signature(block: &mut BeaconBlock<P>, value: SignatureBytes) {
    macro_rules! set {
        ($($variant:ident),*) => {
            match block {
                BeaconBlock::Phase0(_) => panic!("Phase 0 blocks have no sync aggregate"),
                $(BeaconBlock::$variant(block) => {
                    assert_ne!(block.body.sync_aggregate.sync_committee_signature, value);
                    block.body.sync_aggregate.sync_committee_signature = value;
                })*
            }
        };
    }
    set!(Altair, Bellatrix, Capella, Deneb, Electra, Fulu, Gloas)
}

// A valid G2 point (a real BLS signature) over an unrelated message.
fn wrong_message_signature(tag: u8) -> SignatureBytes {
    interop::secret_key(1)
        .sign(H256::repeat_byte(tag))
        .into()
}

// A compressed point that `Signature::try_from(SignatureBytes)` accepts (it is on E2; Grandine's
// deserialization does not check the subgroup) but that is, except with probability ~2^-380, not
// in G2. Found deterministically by rejection sampling of x-coordinates.
fn non_subgroup_signature() -> SignatureBytes {
    let mut state: u64 = 0x2545_f491_4f6c_dd1d;
    for _ in 0..10_000 {
        let mut bytes = [0_u8; 96];
        for byte in &mut bytes {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            *byte = state.to_le_bytes()[0];
        }
        // Compression flag set, infinity flag clear, sign flag clear; keep both Fp limbs < 2^381.
        bytes[0] = (bytes[0] & 0x1f) | 0x80;
        bytes[48] &= 0x1f;
        let candidate = SignatureBytes::from_slice(&bytes);
        if Signature::try_from(candidate).is_ok() {
            return candidate;
        }
    }
    panic!("no on-curve x-coordinate found");
}

fn run_state_transition_cases(phase: Phase) {
    let chain = Chain::build_and_replay(phase);
    let last = chain.blocks.len() - 1;

    // Indices of the blocks to tamper: a mid-epoch block and the epoch-boundary block (slot 16).
    for index in [9, last] {
        let block = chain.blocks[index].as_ref();
        let slot = block.message().slot();
        let proposer_index = block.message().proposer_index();

        // Positive control for the re-building machinery: re-signing the unchanged block must
        // reproduce it exactly and it must be accepted by the client path.
        let rebuilt = chain.rebuild(index, |_| {});
        assert_eq!(&rebuilt, block, "[{phase}] rebuilding an unchanged block must be lossless");
        let mut state = chain.pre_states[index].clone();
        combined::untrusted_state_transition(&chain.config, &chain.pubkey_cache, &mut state, &rebuilt)
            .expect("re-built unchanged block must be accepted");
        marker(format!("[{phase}] positive control slot={slot}: re-built unchanged block accepted"));

        // N1: outer block signature replaced by another valid signature (the previous block's).
        let (message, _) = block.clone().split();
        let tampered = message.with_signature(chain.blocks[index - 1].signature());
        chain.expect_rejected(index, "N1-block-signature-from-other-block", &tampered);

        // N2: RANDAO reveal signed by the right proposer but for the wrong epoch.
        let epoch = misc::compute_epoch_at_slot::<P>(slot);
        let wrong_randao = RandaoEpoch::from(epoch + 1)
            .sign(&chain.config, &chain.pre_states[index], &interop::secret_key(proposer_index))
            .into();
        let tampered = chain.rebuild(index, |message| set_randao_reveal(message, wrong_randao));
        chain.expect_rejected(index, "N2-randao-wrong-epoch", &tampered);

        // N3: first attestation's aggregate signature replaced by a valid signature over another message.
        let tampered = chain.rebuild(index, |message| {
            set_first_attestation_signature(message, wrong_message_signature(0x11));
        });
        chain.expect_rejected(index, "N3-attestation-signature-wrong-message", &tampered);

        // N4: first attestation's signature replaced by an on-curve point outside G2.
        let tampered = chain.rebuild(index, |message| {
            set_first_attestation_signature(message, non_subgroup_signature());
        });
        chain.expect_rejected(index, "N4-attestation-signature-not-in-G2", &tampered);

        // N5: first attestation's signature replaced by the point at infinity.
        let tampered = chain.rebuild(index, |message| {
            set_first_attestation_signature(message, SignatureBytes::empty());
        });
        chain.expect_rejected(index, "N5-attestation-signature-infinity", &tampered);

        // N6: sync aggregate signature replaced by a valid signature over another message.
        if phase >= Phase::Altair {
            let tampered = chain.rebuild(index, |message| {
                set_sync_committee_signature(message, wrong_message_signature(0x22));
            });
            chain.expect_rejected(index, "N6-sync-aggregate-wrong-message", &tampered);
        }
    }

    marker(format!("[{phase}] state-transition cases passed"));
}

// Mirrors `attestation_verifier::attestation_batch_triples` + `verify_attestation_batch_signatures`.
fn verify_attestation_batch(
    config: &Config,
    pubkey_cache: &PubkeyCache,
    attestations: &[Attestation<P>],
    state: &BeaconState<P>,
) -> anyhow::Result<()> {
    let mut verifier = MultiVerifier::default();
    verifier.reserve(attestations.len());

    let triples = attestations
        .iter()
        .map(|attestation| {
            let mut triple = Triple::default();
            match attestation {
                Attestation::Phase0(attestation) => {
                    let indexed_attestation = phase0_helpers::get_indexed_attestation(state, attestation)?;
                    predicates::validate_constructed_indexed_attestation(
                        config,
                        pubkey_cache,
                        state,
                        &indexed_attestation,
                        &mut triple,
                    )?;
                }
                Attestation::Electra(attestation) => {
                    let indexed_attestation = electra_helpers::get_indexed_attestation(state, attestation)?;
                    predicates::validate_constructed_indexed_attestation(
                        config,
                        pubkey_cache,
                        state,
                        &indexed_attestation,
                        &mut triple,
                    )?;
                }
                Attestation::Single(_) => unreachable!("factory produces aggregate-form attestations"),
            }
            Ok(triple)
        })
        .collect::<anyhow::Result<Vec<_>>>()?;

    verifier.extend(triples, SignatureKind::Attestation)?;
    verifier.finish()
}

fn set_attestation_signature(attestation: &mut Attestation<P>, value: SignatureBytes) {
    match attestation {
        Attestation::Phase0(attestation) => attestation.signature = value,
        Attestation::Electra(attestation) => attestation.signature = value,
        Attestation::Single(attestation) => attestation.signature = value,
    }
}

fn attestation_signature(attestation: &Attestation<P>) -> SignatureBytes {
    match attestation {
        Attestation::Phase0(attestation) => attestation.signature,
        Attestation::Electra(attestation) => attestation.signature,
        Attestation::Single(attestation) => attestation.signature,
    }
}

fn run_attestation_batch_cases(phase: Phase) {
    let config = Config::minimal().start_and_stay_in(phase);
    let pubkey_cache = PubkeyCache::default();
    let (genesis_state, _) = factory::min_genesis_state::<P>(&config, &pubkey_cache)
        .expect("genesis state should be constructed");

    // Head state at the start of epoch 1 (state advanced with empty slots).
    let epoch = 1;
    let mut state = genesis_state.as_ref().clone();
    combined::process_slots(&config, &pubkey_cache, &mut state, misc::compute_start_slot_at_epoch::<P>(epoch))
        .expect("slot processing should succeed");
    let state = Arc::new(state);

    // 64 = all validators of the minimal genesis = `attestation_verifier::MAX_BATCH_SIZE`.
    for batch_size in [1_u64, 5, 24, 64] {
        let attestations = (0..batch_size)
            .map(|validator_index| {
                factory::singular_attestation(&config, &pubkey_cache, state.clone_arc(), epoch, validator_index)
                    .expect("attestation should be constructed")
                    .0
            })
            .collect::<Vec<_>>();

        marker(format!("[{phase}] gossip attestation batch n={batch_size}: valid"));
        verify_attestation_batch(&config, &pubkey_cache, &attestations, &state)
            .unwrap_or_else(|error| panic!("[{phase}] valid batch n={batch_size} rejected: {error:#}"));

        let bad = (batch_size / 2) as usize;

        if batch_size > 1 {
            // B1: two attestations' signatures swapped (both valid G2 points, wrong pairing).
            let mut tampered = attestations.clone();
            let other = (bad + 1) % attestations.len();
            let first = attestation_signature(&tampered[bad]);
            let second = attestation_signature(&tampered[other]);
            set_attestation_signature(&mut tampered[bad], second);
            set_attestation_signature(&mut tampered[other], first);
            marker(format!("[{phase}] gossip attestation batch n={batch_size}: B1 swapped signatures"));
            let error = verify_attestation_batch(&config, &pubkey_cache, &tampered, &state)
                .expect_err("batch with swapped signatures must be rejected");
            assert!(error.chain().any(|cause| cause.to_string() == MULTI_INVALID), "{error:#}");
        }

        // B2: one signature replaced by a valid signature over another message.
        let mut tampered = attestations.clone();
        set_attestation_signature(&mut tampered[bad], wrong_message_signature(0x33));
        marker(format!("[{phase}] gossip attestation batch n={batch_size}: B2 wrong-message signature"));
        let error = verify_attestation_batch(&config, &pubkey_cache, &tampered, &state)
            .expect_err("batch with a wrong-message signature must be rejected");
        assert!(error.chain().any(|cause| cause.to_string() == MULTI_INVALID), "{error:#}");

        // B3: one signature replaced by an on-curve point outside G2.
        let mut tampered = attestations.clone();
        set_attestation_signature(&mut tampered[bad], non_subgroup_signature());
        marker(format!("[{phase}] gossip attestation batch n={batch_size}: B3 non-G2 signature"));
        let error = verify_attestation_batch(&config, &pubkey_cache, &tampered, &state)
            .expect_err("batch with a non-G2 signature must be rejected");
        assert!(error.chain().any(|cause| cause.to_string() == MULTI_INVALID), "{error:#}");
    }

    marker(format!("[{phase}] attestation-batch cases passed"));
}

#[test]
fn non_subgroup_signature_decodes() {
    let bytes = non_subgroup_signature();
    assert!(Signature::try_from(bytes).is_ok());
    marker(format!("non-G2 test point: {bytes:?}"));
}

macro_rules! phase_tests {
    ($($phase:ident => $transition:ident, $batch:ident;)*) => {
        $(
            #[test]
            fn $transition() {
                run_state_transition_cases(Phase::$phase);
            }

            #[test]
            fn $batch() {
                run_attestation_batch_cases(Phase::$phase);
            }
        )*
    };
}

phase_tests! {
    Phase0 => phase0_state_transition, phase0_attestation_batch;
    Altair => altair_state_transition, altair_attestation_batch;
    Bellatrix => bellatrix_state_transition, bellatrix_attestation_batch;
    Capella => capella_state_transition, capella_attestation_batch;
    Deneb => deneb_state_transition, deneb_attestation_batch;
    Electra => electra_state_transition, electra_attestation_batch;
    Fulu => fulu_state_transition, fulu_attestation_batch;
}
