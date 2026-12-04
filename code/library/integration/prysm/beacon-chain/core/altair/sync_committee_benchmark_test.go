package altair_test

import (
	"testing"

	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/altair"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/helpers"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/signing"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/time"
	p2pType "github.com/OffchainLabs/prysm/v7/beacon-chain/p2p/types"
	"github.com/OffchainLabs/prysm/v7/config/params"
	"github.com/OffchainLabs/prysm/v7/crypto/bls"
	"github.com/OffchainLabs/prysm/v7/testing/require"
	"github.com/OffchainLabs/prysm/v7/testing/util"
	"github.com/OffchainLabs/prysm/v7/time/slots"
)

func BenchmarkBeaconNode_VerifySyncCommitteeSig(b *testing.B) {
	st, privKeys := util.DeterministicGenesisStateAltair(b, params.BeaconConfig().MaxValidatorsPerCommittee)
	require.NoError(b, st.SetSlot(1))

	committee, err := altair.NextSyncCommittee(b.Context(), st)
	require.NoError(b, err)
	require.NoError(b, st.SetCurrentSyncCommittee(committee))

	indices, err := altair.NextSyncCommitteeIndices(b.Context(), st)
	require.NoError(b, err)
	ps := slots.PrevSlot(st.Slot())
	pbr, err := helpers.BlockRootAtSlot(st, ps)
	require.NoError(b, err)

	sigs := make([]bls.Signature, len(indices))
	pks := make([]bls.PublicKey, len(indices))
	for i, idx := range indices {
		blockRootBytes := p2pType.SSZBytes(pbr)
		sigBytes, err := signing.ComputeDomainAndSign(st, time.CurrentEpoch(st), &blockRootBytes, params.BeaconConfig().DomainSyncCommittee, privKeys[idx])
		require.NoError(b, err)
		sig, err := bls.SignatureFromBytes(sigBytes)
		require.NoError(b, err)
		sigs[i] = sig
		pks[i] = privKeys[idx].PublicKey()
	}
	aggregatedSig := bls.AggregateSignatures(sigs).Marshal()

	b.ReportAllocs()
	b.ResetTimer()

	for b.Loop() {
		require.NoError(b, altair.VerifySyncCommitteeSig(st, pks, aggregatedSig))
	}
}
