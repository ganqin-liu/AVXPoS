//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"testing"
	"unsafe"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	"github.com/OffchainLabs/prysm/v7/testing/require"
)

// BenchmarkSingleVerifyAligned is a diagnostic benchmark for the non-batched
// verification path. It separates the full Prysm API, the direct blst binding,
// the AVX bridge call, and a cgo noop so single-instance results can be
// interpreted without confusing them with the batched FAV/MAV results.
func BenchmarkSingleVerifyAligned(b *testing.B) {
	msg := [32]byte{
		0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
		0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x50, 0x51,
		0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
		0x5a, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 0x60, 0x61,
	}
	sk, err := RandKey()
	require.NoError(b, err)
	sig := sk.Sign(msg[:]).(*Signature)
	pk := sk.PublicKey().(*PublicKey)
	backend := ActiveBackend()

	b.Logf("active backend: %s", backend)

	b.Run("SignatureVerify/backend="+backend, func(b *testing.B) {
		b.ReportAllocs()
		b.ResetTimer()
		for b.Loop() {
			if !sig.Verify(pk, msg[:]) {
				b.Fatal("could not verify signature")
			}
		}
	})

	b.Run("BLSTBindingVerify", func(b *testing.B) {
		b.ReportAllocs()
		b.ResetTimer()
		for b.Loop() {
			if !sig.s.Verify(false, pk.p, false, msg[:], dst) {
				b.Fatal("could not verify signature")
			}
		}
	})

	b.Run("AVXBridgeVerifyMinPkAffine", func(b *testing.B) {
		b.ReportAllocs()
		b.ResetTimer()
		for b.Loop() {
			if !avxbridge.VerifyMinPkAffine(
				unsafe.Pointer(sig.s),
				unsafe.Pointer(pk.p),
				msg[:],
				dst,
			) {
				b.Fatal("could not verify signature")
			}
		}
	})

	b.Run("AVXBridgeCgoNoop", func(b *testing.B) {
		b.ReportAllocs()
		b.ResetTimer()
		for b.Loop() {
			if !avxbridge.CgoNoop() {
				b.Fatal("unexpected cgo noop failure")
			}
		}
	})
}
