package blocks_test

import (
	"testing"

	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/blocks"
	"github.com/OffchainLabs/prysm/v7/crypto/bls"
	"github.com/OffchainLabs/prysm/v7/testing/require"
	"github.com/OffchainLabs/prysm/v7/testing/util"
)

func BenchmarkBeaconNode_AttestationSignatureBatchVerify_Electra(b *testing.B) {
	const attestationCount = 32

	ctx := b.Context()
	st, keys := util.DeterministicGenesisStateElectra(b, attestationCount)
	atts, err := util.GenerateAttestations(st, keys, attestationCount, 1, false)
	require.NoError(b, err)

	b.ReportAllocs()
	b.ResetTimer()

	for b.Loop() {
		set, err := blocks.AttestationSignatureBatch(ctx, st, atts)
		require.NoError(b, err)
		valid, err := set.Verify()
		require.NoError(b, err)
		if !valid {
			b.Fatal("attestation batch verification failed")
		}
	}
}

func BenchmarkBeaconNode_AttestationSignatureBatchVerify_PreElectra(b *testing.B) {
	const attestationCount = 32

	ctx := b.Context()
	st, keys := util.DeterministicGenesisState(b, attestationCount)
	atts, err := util.GenerateAttestations(st, keys, attestationCount, 1, false)
	require.NoError(b, err)

	b.ReportAllocs()
	b.ResetTimer()

	for b.Loop() {
		set, err := blocks.AttestationSignatureBatch(ctx, st, atts)
		require.NoError(b, err)
		valid, err := set.Verify()
		require.NoError(b, err)
		if !valid {
			b.Fatal("attestation batch verification failed")
		}
	}
}

func BenchmarkBeaconNode_AttestationSignatureBatchVerifyOnly_Electra(b *testing.B) {
	const attestationCount = 32

	ctx := b.Context()
	st, keys := util.DeterministicGenesisStateElectra(b, attestationCount)
	atts, err := util.GenerateAttestations(st, keys, attestationCount, 1, false)
	require.NoError(b, err)
	set, err := blocks.AttestationSignatureBatch(ctx, st, atts)
	require.NoError(b, err)

	b.ReportAllocs()
	b.ResetTimer()

	for b.Loop() {
		copied := &bls.SignatureBatch{
			Signatures: set.Signatures,
			PublicKeys: set.PublicKeys,
			Messages:   set.Messages,
		}
		valid, err := copied.Verify()
		require.NoError(b, err)
		if !valid {
			b.Fatal("attestation batch verify-only failed")
		}
	}
}
