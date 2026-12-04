package bls

import (
	"fmt"
	"testing"

	blstimpl "github.com/OffchainLabs/prysm/v7/crypto/bls/blst"
)

// BenchmarkSignatureBatchFailurePath measures Prysm's public verbose batch
// path without changing its failure policy. The one-invalid cases contain a
// correctly encoded, subgroup-valid signature over the wrong message. They
// therefore exercise one failed VerifyMultipleSignatures call followed by
// Prysm's existing per-signature diagnostic scan.
func BenchmarkSignatureBatchFailurePath(b *testing.B) {
	backend := blstimpl.ActiveBackend()
	b.Logf("active backend: %s", backend)

	for _, n := range []int{32, 128, 780} {
		validSet, invalidSet := newFailurePathBenchmarkSets(b, n)

		b.Run(fmt.Sprintf("backend=%s/n=%d/valid-total", backend, n), func(b *testing.B) {
			b.ReportAllocs()
			for b.Loop() {
				valid, err := validSet.VerifyVerbosely()
				if err != nil || !valid {
					b.Fatalf("valid batch rejected: valid=%t err=%v", valid, err)
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
		})

		b.Run(fmt.Sprintf("backend=%s/n=%d/one-invalid-initial", backend, n), func(b *testing.B) {
			b.ReportAllocs()
			for b.Loop() {
				valid, err := invalidSet.Verify()
				if err != nil || valid {
					b.Fatalf("well-formed invalid batch result: valid=%t err=%v", valid, err)
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
		})

		b.Run(fmt.Sprintf("backend=%s/n=%d/one-invalid-total", backend, n), func(b *testing.B) {
			b.ReportAllocs()
			for b.Loop() {
				valid, err := invalidSet.VerifyVerbosely()
				if err == nil || valid {
					b.Fatalf("verbose invalid batch result: valid=%t err=%v", valid, err)
				}
			}
			b.ReportMetric(float64(n), "fallback-checks/op")
			b.ReportMetric(float64(n), "inputs/op")
			b.ReportMetric(1, "invalid-items/op")
		})
	}
}

func newFailurePathBenchmarkSets(b *testing.B, n int) (*SignatureBatch, *SignatureBatch) {
	b.Helper()
	if n < 1 {
		b.Fatal("benchmark batch size must be positive")
	}

	validSet := &SignatureBatch{
		Signatures:   make([][]byte, n),
		PublicKeys:   make([]PublicKey, n),
		Messages:     make([][32]byte, n),
		Descriptions: make([]string, n),
	}
	invalidIndex := n / 2
	var invalidSignature []byte

	for i := range n {
		key, err := RandKey()
		if err != nil {
			b.Fatalf("generate key %d: %v", i, err)
		}
		message := [32]byte{
			'i', 'n', 'v', 'a', 'l', 'i', 'd', '-', 'p', 'a', 't', 'h',
			byte(i), byte(i >> 8),
		}
		validSet.Signatures[i] = key.Sign(message[:]).Marshal()
		validSet.PublicKeys[i] = key.PublicKey()
		validSet.Messages[i] = message
		validSet.Descriptions[i] = fmt.Sprintf("failure-path input %d", i)

		if i == invalidIndex {
			wrongMessage := message
			wrongMessage[31] = 1
			invalidSignature = key.Sign(wrongMessage[:]).Marshal()
		}
	}

	invalidSet := validSet.Copy()
	invalidSet.Signatures[invalidIndex] = invalidSignature
	return validSet, invalidSet
}
