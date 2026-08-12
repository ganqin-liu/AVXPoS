//go:build ((linux && amd64) || (linux && arm64) || (darwin && amd64) || (darwin && arm64) || (windows && amd64)) && !blst_disabled

package blst_test

import (
	"fmt"
	"runtime"
	"testing"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/common"
	"github.com/OffchainLabs/prysm/v7/testing/require"
	blstbindings "github.com/supranational/blst/bindings/go"
)

func skipUnlessBackend(b *testing.B, backend string) {
	b.Helper()
	if active := blst.ActiveBackend(); active != backend {
		b.Skipf("skipping backend-specific benchmark: active=%s want=%s", active, backend)
	}
}

func BenchmarkSignature_Verify(b *testing.B) {
	sk, err := blst.RandKey()
	require.NoError(b, err)

	msg := []byte("Some msg")
	sig := sk.Sign(msg)

	for b.Loop() {
		if !sig.Verify(sk.PublicKey(), msg) {
			b.Fatal("could not verify sig")
		}
	}
}

func BenchmarkSignature_AggregateVerify(b *testing.B) {
	sigN := 128 // MAX_ATTESTATIONS per block.

	var pks []common.PublicKey
	var sigs []common.Signature
	var msgs [][32]byte
	for i := range sigN {
		msg := [32]byte{'s', 'i', 'g', 'n', 'e', 'd', byte(i)}
		sk, err := blst.RandKey()
		require.NoError(b, err)
		sig := sk.Sign(msg[:])
		pks = append(pks, sk.PublicKey())
		sigs = append(sigs, sig)
		msgs = append(msgs, msg)
	}
	aggregated := blst.AggregateSignatures(sigs)

	b.ReportAllocs()
	for b.Loop() {
		if !aggregated.AggregateVerify(pks, msgs) {
			b.Fatal("could not verify aggregate sig")
		}
	}
}

func BenchmarkSecretKey_Marshal(b *testing.B) {
	key, err := blst.RandKey()
	require.NoError(b, err)
	d := key.Marshal()

	for b.Loop() {
		_, err := blst.SecretKeyFromBytes(d)
		_ = err
	}
}

func BenchmarkVerifyMultipleSignatures_Attestations(b *testing.B) {
	const n = 128 // attestation-like block batch size

	sigs := make([][]byte, 0, n)
	pks := make([]common.PublicKey, 0, n)
	msgs := make([][32]byte, 0, n)
	for i := 0; i < n; i++ {
		msg := [32]byte{'a', 't', 't', byte(i)}
		sk, err := blst.RandKey()
		require.NoError(b, err)
		sig := sk.Sign(msg[:])
		sigs = append(sigs, sig.Marshal())
		pks = append(pks, sk.PublicKey())
		msgs = append(msgs, msg)
	}

	b.ReportAllocs()
	for b.Loop() {
		ok, err := blst.VerifyMultipleSignatures(sigs, msgs, pks)
		if err != nil || !ok {
			b.Fatalf("could not verify signature batch: ok=%v err=%v", ok, err)
		}
	}
}

func BenchmarkFastAggregateVerify_SyncCommittee(b *testing.B) {
	const n = 512 // sync committee size

	msg := [32]byte{'s', 'y', 'n', 'c'}
	pks := make([]common.PublicKey, 0, n)
	sigs := make([]common.Signature, 0, n)
	for i := 0; i < n; i++ {
		sk, err := blst.RandKey()
		require.NoError(b, err)
		pks = append(pks, sk.PublicKey())
		sigs = append(sigs, sk.Sign(msg[:]))
	}
	aggSig := blst.AggregateSignatures(sigs)

	b.ReportAllocs()
	for b.Loop() {
		if !aggSig.FastAggregateVerify(pks, msg) {
			b.Fatal("could not fast-aggregate-verify")
		}
	}
}

func BenchmarkFastAggregateVerify_Scale50To500(b *testing.B) {
	const maxN = 500

	msg := [32]byte{'s', 'y', 'n', 'c', '-', 's', 'c', 'a', 'l', 'e'}
	pks := make([]common.PublicKey, 0, maxN)
	sigs := make([]common.Signature, 0, maxN)
	for i := 0; i < maxN; i++ {
		sk, err := blst.RandKey()
		require.NoError(b, err)
		pks = append(pks, sk.PublicKey())
		sigs = append(sigs, sk.Sign(msg[:]))
	}

	for n := 50; n <= maxN; n += 50 {
		aggSig := blst.AggregateSignatures(sigs[:n])
		b.Run(fmt.Sprintf("n=%d", n), func(b *testing.B) {
			b.ReportAllocs()
			b.ResetTimer()
			for b.Loop() {
				if !aggSig.FastAggregateVerify(pks[:n], msg) {
					b.Fatal("could not fast-aggregate-verify")
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
		})
	}
}

func BenchmarkVerifyMultipleSignatures_Scale50To500(b *testing.B) {
	const maxN = 500

	sigs := make([][]byte, 0, maxN)
	pks := make([]common.PublicKey, 0, maxN)
	msgs := make([][32]byte, 0, maxN)
	for i := 0; i < maxN; i++ {
		msg := [32]byte{
			'a', 't', 't', '-', 's', 'c', 'a', 'l', 'e',
			byte(i), byte(i >> 8),
		}
		sk, err := blst.RandKey()
		require.NoError(b, err)
		sigs = append(sigs, sk.Sign(msg[:]).Marshal())
		pks = append(pks, sk.PublicKey())
		msgs = append(msgs, msg)
	}

	for n := 50; n <= maxN; n += 50 {
		b.Run(fmt.Sprintf("n=%d", n), func(b *testing.B) {
			b.ReportAllocs()
			b.ResetTimer()
			for b.Loop() {
				ok, err := blst.VerifyMultipleSignatures(sigs[:n], msgs[:n], pks[:n])
				if err != nil || !ok {
					b.Fatalf("could not verify signature batch: ok=%v err=%v", ok, err)
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
		})
	}
}

// BenchmarkVerifyMultipleSignatures_SmallBatches covers the small VMS sizes
// reported in the paper. These sizes bracket the distribution observed in the
// steady-state mainnet trace while exercising the same public Prysm API as the
// larger scale sweep.
func BenchmarkVerifyMultipleSignatures_SmallBatches(b *testing.B) {
	sizes := []int{1, 2, 3, 4, 6, 8, 12, 16, 24, 32}
	const maxN = 32

	sigs := make([][]byte, 0, maxN)
	pks := make([]common.PublicKey, 0, maxN)
	msgs := make([][32]byte, 0, maxN)
	for i := 0; i < maxN; i++ {
		msg := [32]byte{
			's', 'm', 'a', 'l', 'l', '-', 'v', 'm', 's',
			byte(i), byte(i >> 8),
		}
		sk, err := blst.RandKey()
		require.NoError(b, err)
		sigs = append(sigs, sk.Sign(msg[:]).Marshal())
		pks = append(pks, sk.PublicKey())
		msgs = append(msgs, msg)
	}

	for _, n := range sizes {
		n := n
		b.Run(fmt.Sprintf("n=%d", n), func(b *testing.B) {
			b.ReportAllocs()
			b.ResetTimer()
			for b.Loop() {
				ok, err := blst.VerifyMultipleSignatures(sigs[:n], msgs[:n], pks[:n])
				if err != nil || !ok {
					b.Fatalf("could not verify signature batch: ok=%v err=%v", ok, err)
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
		})
	}
}

func BenchmarkFastAggregateVerify_GOMAXPROCS1To32_N512(b *testing.B) {
	skipUnlessBackend(b, "blst")

	const n = 512

	msg := [32]byte{'s', 'y', 'n', 'c', '-', 'w', 'o', 'r', 'k', 'e', 'r'}
	pks := make([]common.PublicKey, 0, n)
	sigs := make([]common.Signature, 0, n)
	for i := 0; i < n; i++ {
		sk, err := blst.RandKey()
		require.NoError(b, err)
		pks = append(pks, sk.PublicKey())
		sigs = append(sigs, sk.Sign(msg[:]))
	}
	aggSig := blst.AggregateSignatures(sigs)

	for procs := 1; procs <= 32; procs++ {
		procs := procs
		b.Run(fmt.Sprintf("gomaxprocs=%d", procs), func(b *testing.B) {
			oldProcs := runtime.GOMAXPROCS(procs)
			blstbindings.SetMaxProcs(procs)
			defer func() {
				runtime.GOMAXPROCS(oldProcs)
				blstbindings.SetMaxProcs(oldProcs)
			}()

			b.ReportAllocs()
			b.ResetTimer()
			for b.Loop() {
				if !aggSig.FastAggregateVerify(pks, msg) {
					b.Fatal("could not fast-aggregate-verify")
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
			b.ReportMetric(float64(procs), "gomaxprocs")
		})
	}
}

// BenchmarkRealVerifyPath_BackendCompare times the public Prysm BLS APIs used
// by the paper's integrated evaluation. Setup work such as key generation and
// signature aggregation is outside the timer; each timed operation still
// includes Prysm dispatch, Go-side buffer preparation, cgo crossings, worker
// scheduling, and the selected native backend.
func BenchmarkRealVerifyPath_BackendCompare(b *testing.B) {
	backend := blst.ActiveBackend()
	b.Logf("active backend: %s", backend)

	b.Run("backend="+backend+"/Verify/n=1", func(b *testing.B) {
		msg := [32]byte{'r', 'e', 'a', 'l', '-', 'v', 'e', 'r', 'i', 'f', 'y'}
		sk, err := blst.RandKey()
		require.NoError(b, err)
		sig := sk.Sign(msg[:])
		pk := sk.PublicKey()

		b.ReportAllocs()
		b.ResetTimer()
		for b.Loop() {
			if !sig.Verify(pk, msg[:]) {
				b.Fatal("could not verify signature")
			}
		}
		b.ReportMetric(1, "inputs/op")
	})

	b.Run("backend="+backend+"/FAV/n=512", func(b *testing.B) {
		const n = 512
		msg := [32]byte{'r', 'e', 'a', 'l', '-', 'f', 'a', 'v'}
		pks := make([]common.PublicKey, 0, n)
		sigs := make([]common.Signature, 0, n)
		for i := 0; i < n; i++ {
			sk, err := blst.RandKey()
			require.NoError(b, err)
			pks = append(pks, sk.PublicKey())
			sigs = append(sigs, sk.Sign(msg[:]))
		}
		aggSig := blst.AggregateSignatures(sigs)

		b.ReportAllocs()
		b.ResetTimer()
		for b.Loop() {
			if !aggSig.FastAggregateVerify(pks, msg) {
				b.Fatal("could not fast-aggregate-verify")
			}
		}
		b.ReportMetric(float64(n), "inputs/op")
	})

	for n := 50; n <= 1000; n += 50 {
		n := n
		b.Run(fmt.Sprintf("backend=%s/MAV/n=%d", backend, n), func(b *testing.B) {
			sigs := make([][]byte, 0, n)
			pks := make([]common.PublicKey, 0, n)
			msgs := make([][32]byte, 0, n)
			for i := 0; i < n; i++ {
				msg := [32]byte{
					'r', 'e', 'a', 'l', '-', 'm', 'a', 'v',
					byte(i), byte(i >> 8),
				}
				sk, err := blst.RandKey()
				require.NoError(b, err)
				sigs = append(sigs, sk.Sign(msg[:]).Marshal())
				pks = append(pks, sk.PublicKey())
				msgs = append(msgs, msg)
			}

			b.ReportAllocs()
			b.ResetTimer()
			for b.Loop() {
				ok, err := blst.VerifyMultipleSignatures(sigs, msgs, pks)
				if err != nil || !ok {
					b.Fatalf("could not verify signature batch: ok=%v err=%v", ok, err)
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
		})
	}
}

func BenchmarkVerifyMultipleSignatures_GOMAXPROCS1To32_N256(b *testing.B) {
	skipUnlessBackend(b, "blst")

	const n = 256

	sigs := make([][]byte, 0, n)
	pks := make([]common.PublicKey, 0, n)
	msgs := make([][32]byte, 0, n)
	for i := 0; i < n; i++ {
		msg := [32]byte{
			'a', 't', 't', '-', 'w', 'o', 'r', 'k', 'e', 'r',
			byte(i), byte(i >> 8),
		}
		sk, err := blst.RandKey()
		require.NoError(b, err)
		sigs = append(sigs, sk.Sign(msg[:]).Marshal())
		pks = append(pks, sk.PublicKey())
		msgs = append(msgs, msg)
	}

	for procs := 1; procs <= 32; procs++ {
		procs := procs
		b.Run(fmt.Sprintf("gomaxprocs=%d", procs), func(b *testing.B) {
			oldProcs := runtime.GOMAXPROCS(procs)
			blstbindings.SetMaxProcs(procs)
			defer func() {
				runtime.GOMAXPROCS(oldProcs)
				blstbindings.SetMaxProcs(oldProcs)
			}()

			b.ReportAllocs()
			b.ResetTimer()
			for b.Loop() {
				ok, err := blst.VerifyMultipleSignatures(sigs, msgs, pks)
				if err != nil || !ok {
					b.Fatalf("could not verify signature batch: ok=%v err=%v", ok, err)
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
			b.ReportMetric(float64(procs), "gomaxprocs")
		})
	}
}
