//go:build linux && amd64 && !blst_disabled

package blst_test

import (
	"fmt"
	"testing"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/common"
	"github.com/OffchainLabs/prysm/v7/testing/require"
)

func BenchmarkFastAggregateVerify_AVXWorkers1To32_N512(b *testing.B) {
	skipUnlessBackend(b, "avx")

	const n = 512

	msg := [32]byte{'s', 'y', 'n', 'c', '-', 'a', 'v', 'x', '-', 'w', 'o', 'r', 'k', 'e', 'r'}
	pks := make([]common.PublicKey, 0, n)
	sigs := make([]common.Signature, 0, n)
	for i := 0; i < n; i++ {
		sk, err := blst.RandKey()
		require.NoError(b, err)
		pks = append(pks, sk.PublicKey())
		sigs = append(sigs, sk.Sign(msg[:]))
	}
	aggSig := blst.AggregateSignatures(sigs)

	for workers := 1; workers <= 32; workers++ {
		workers := workers
		b.Run(fmt.Sprintf("workers=%d", workers), func(b *testing.B) {
			b.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", fmt.Sprint(workers))

			b.ReportAllocs()
			b.ResetTimer()
			for b.Loop() {
				if !aggSig.FastAggregateVerify(pks, msg) {
					b.Fatal("could not fast-aggregate-verify")
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
			b.ReportMetric(float64(workers), "requested_workers")
		})
	}
}

func BenchmarkVerifyMultipleSignatures_AVXWorkers1To32_N256(b *testing.B) {
	skipUnlessBackend(b, "avx")

	const n = 256

	sigs := make([][]byte, 0, n)
	pks := make([]common.PublicKey, 0, n)
	msgs := make([][32]byte, 0, n)
	for i := 0; i < n; i++ {
		msg := [32]byte{
			'a', 't', 't', '-', 'a', 'v', 'x', '-', 'w', 'o', 'r', 'k', 'e', 'r',
			byte(i), byte(i >> 8),
		}
		sk, err := blst.RandKey()
		require.NoError(b, err)
		sigs = append(sigs, sk.Sign(msg[:]).Marshal())
		pks = append(pks, sk.PublicKey())
		msgs = append(msgs, msg)
	}

	for workers := 1; workers <= 32; workers++ {
		workers := workers
		b.Run(fmt.Sprintf("workers=%d", workers), func(b *testing.B) {
			b.Setenv("PRYSM_AVX_BATCH_WORKERS", fmt.Sprint(workers))
			
			actualWorkers, _ := avxbridge.MAVBatchPlanForTesting(n)

			b.ReportAllocs()
			b.ResetTimer()
			for b.Loop() {
				ok, err := blst.VerifyMultipleSignatures(sigs, msgs, pks)
				if err != nil || !ok {
					b.Fatalf("could not verify signature batch: ok=%v err=%v", ok, err)
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
			b.ReportMetric(float64(workers), "requested_workers")
			b.ReportMetric(float64(actualWorkers), "actual_workers")
		})
	}
}