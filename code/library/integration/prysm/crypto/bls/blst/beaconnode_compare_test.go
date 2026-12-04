//go:build linux && amd64 && !blst_disabled

package blst_test

import (
	"os"
	"testing"
	"time"

	"github.com/OffchainLabs/go-bitfield"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/altair"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/blocks"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/helpers"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/signing"
	coretime "github.com/OffchainLabs/prysm/v7/beacon-chain/core/time"
	p2pType "github.com/OffchainLabs/prysm/v7/beacon-chain/p2p/types"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/state"
	"github.com/OffchainLabs/prysm/v7/config/params"
	"github.com/OffchainLabs/prysm/v7/consensus-types/primitives"
	"github.com/OffchainLabs/prysm/v7/crypto/bls"
	ethpb "github.com/OffchainLabs/prysm/v7/proto/prysm/v1alpha1"
	"github.com/OffchainLabs/prysm/v7/testing/require"
	"github.com/OffchainLabs/prysm/v7/testing/util"
	"github.com/OffchainLabs/prysm/v7/time/slots"
)

func TestBeaconNodeCompare_AttestationsAndSyncCommittee(t *testing.T) {
	const attestationCount = 2
	const attestationFullRounds = 5
	const attestationVerifyOnlyRounds = 10
	const syncRounds = 3

	backend := os.Getenv("PRYSM_BLS_BACKEND")
	if backend == "" {
		backend = "blst"
	}

	t.Run("attestations_electra_batch_verify", func(t *testing.T) {
		ctx := t.Context()
		st, atts := buildElectraAttestationBatchFixture(t)

		var total time.Duration
		for range attestationFullRounds {
			start := time.Now()
			set, err := blocks.AttestationSignatureBatch(ctx, st, atts)
			require.NoError(t, err)
			valid, err := set.Verify()
			require.NoError(t, err)
			if !valid {
				t.Fatal("attestation batch verification failed")
			}
			total += time.Since(start)
		}

		t.Logf("backend=%s case=attestations_electra_batch_verify attestation_count=%d rounds=%d total=%s avg=%s",
			backend, attestationCount, attestationFullRounds, total, total/time.Duration(attestationFullRounds))
	})

	t.Run("attestations_electra_verify_only", func(t *testing.T) {
		ctx := t.Context()
		st, atts := buildElectraAttestationBatchFixture(t)
		set, err := blocks.AttestationSignatureBatch(ctx, st, atts)
		require.NoError(t, err)

		var total time.Duration
		for range attestationVerifyOnlyRounds {
			copied := &bls.SignatureBatch{
				Signatures: set.Signatures,
				PublicKeys: set.PublicKeys,
				Messages:   set.Messages,
			}
			start := time.Now()
			valid, err := copied.Verify()
			require.NoError(t, err)
			if !valid {
				t.Fatal("attestation verify-only failed")
			}
			total += time.Since(start)
		}

		t.Logf("backend=%s case=attestations_electra_verify_only attestation_count=%d rounds=%d total=%s avg=%s",
			backend, attestationCount, attestationVerifyOnlyRounds, total, total/time.Duration(attestationVerifyOnlyRounds))
	})

	t.Run("sync_committee_verify", func(t *testing.T) {
		st, privKeys := util.DeterministicGenesisStateAltair(t, params.BeaconConfig().MaxValidatorsPerCommittee)
		require.NoError(t, st.SetSlot(1))

		committee, err := altair.NextSyncCommittee(t.Context(), st)
		require.NoError(t, err)
		require.NoError(t, st.SetCurrentSyncCommittee(committee))

		indices, err := altair.NextSyncCommitteeIndices(t.Context(), st)
		require.NoError(t, err)
		ps := slots.PrevSlot(st.Slot())
		pbr, err := helpers.BlockRootAtSlot(st, ps)
		require.NoError(t, err)

		sigs := make([]bls.Signature, len(indices))
		pks := make([]bls.PublicKey, len(indices))
		for i, idx := range indices {
			blockRootBytes := p2pType.SSZBytes(pbr)
			sigBytes, err := signing.ComputeDomainAndSign(st, coretime.CurrentEpoch(st), &blockRootBytes, params.BeaconConfig().DomainSyncCommittee, privKeys[idx])
			require.NoError(t, err)
			sig, err := bls.SignatureFromBytes(sigBytes)
			require.NoError(t, err)
			sigs[i] = sig
			pks[i] = privKeys[idx].PublicKey()
		}
		aggregatedSig := bls.AggregateSignatures(sigs).Marshal()

		var total time.Duration
		for range syncRounds {
			start := time.Now()
			require.NoError(t, altair.VerifySyncCommitteeSig(st, pks, aggregatedSig))
			total += time.Since(start)
		}

		t.Logf("backend=%s case=sync_committee_verify committee_size=%d rounds=%d total=%s avg=%s",
			backend, len(indices), syncRounds, total, total/time.Duration(syncRounds))
	})
}

func buildElectraAttestationBatchFixture(t *testing.T) (state.BeaconState, []ethpb.Att) {
	numValidators := uint64(params.BeaconConfig().SlotsPerEpoch.Mul(4))
	validators := make([]*ethpb.Validator, numValidators)
	_, keys, err := util.DeterministicDepositsAndKeys(numValidators)
	require.NoError(t, err)
	for i := range validators {
		validators[i] = &ethpb.Validator{
			ExitEpoch:             params.BeaconConfig().FarFutureEpoch,
			PublicKey:             keys[i].PublicKey().Marshal(),
			WithdrawalCredentials: make([]byte, 32),
		}
	}

	st, err := util.NewBeaconStateElectra()
	require.NoError(t, err)
	require.NoError(t, st.SetSlot(5))
	require.NoError(t, st.SetValidators(validators))

	comm1, err := helpers.BeaconCommitteeFromState(t.Context(), st, 1, 0)
	require.NoError(t, err)
	commBits1 := primitives.NewAttestationCommitteeBits()
	commBits1.SetBitAt(0, true)
	att1 := util.HydrateAttestationElectra(&ethpb.AttestationElectra{
		AggregationBits: bitfield.NewBitlist(uint64(len(comm1))),
		CommitteeBits:   commBits1,
		Data: &ethpb.AttestationData{
			Slot: 1,
		},
	})

	domain, err := signing.Domain(st.Fork(), st.Fork().Epoch, params.BeaconConfig().DomainBeaconAttester, st.GenesisValidatorsRoot())
	require.NoError(t, err)
	root, err := signing.ComputeSigningRoot(att1.Data, domain)
	require.NoError(t, err)
	var sigs []bls.Signature
	for i, u := range comm1 {
		att1.AggregationBits.SetBitAt(uint64(i), true)
		sigs = append(sigs, keys[u].Sign(root[:]))
	}
	att1.Signature = bls.AggregateSignatures(sigs).Marshal()

	comm2, err := helpers.BeaconCommitteeFromState(t.Context(), st, 1, 1)
	require.NoError(t, err)
	commBits2 := primitives.NewAttestationCommitteeBits()
	commBits2.SetBitAt(1, true)
	att2 := util.HydrateAttestationElectra(&ethpb.AttestationElectra{
		AggregationBits: bitfield.NewBitlist(uint64(len(comm2))),
		CommitteeBits:   commBits2,
		Data: &ethpb.AttestationData{
			Slot: 1,
		},
	})
	root, err = signing.ComputeSigningRoot(att2.Data, domain)
	require.NoError(t, err)
	sigs = nil
	for i, u := range comm2 {
		att2.AggregationBits.SetBitAt(uint64(i), true)
		sigs = append(sigs, keys[u].Sign(root[:]))
	}
	att2.Signature = bls.AggregateSignatures(sigs).Marshal()

	return st, []ethpb.Att{att1, att2}
}
