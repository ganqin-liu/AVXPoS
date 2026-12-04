//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"bytes"
	"fmt"
	"os"
	"strconv"
	"testing"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	blstlib "github.com/supranational/blst/bindings/go"
)

// Same ELF and C archive, isolating only affine versus projective worker
// partials. This excludes the final hash/pairing and the caller's key copy.
func BenchmarkBackendOptimizationAggregation(b *testing.B) {
	if !avxbridge.Available() {
		b.Skip("required ISA unavailable")
	}
	f := makeBackend4Fixture(b, 520)
	points := make([]blstPublicKey, 520)
	for i := range points {
		points[i] = *f.keys[i].(*PublicKey).p
	}
	round, _ := strconv.Atoi(os.Getenv("OPT_BENCH_ROUND"))
	functions := []func([]blstPublicKey) *blstPublicKey{aggregateP1AffineValuesForFAV4Affine, aggregateP1AffineValuesForFAV4Projective}
	for _, n := range []int{500, 512} {
		var want [8][]byte
		b.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", "1")
		for i := range want {
			want[i] = aggregateP1AffineValuesForFAV4Affine(points[i : i+n]).Serialize()
		}
		for _, w := range []string{"1", "2", "4"} {
			for j := range functions {
				mode := (j + round) % 2
				b.Run(fmt.Sprintf("n=%d/workers=%s/mode=%d", n, w, mode), func(b *testing.B) {
					b.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", w)
					check := func(i int) {
						p := functions[mode](points[i : i+n])
						if p == nil || !bytes.Equal(p.Serialize(), want[i]) {
							b.Fatal("aggregation check")
						}
					}
					for i := range 8 {
						check(i)
					}
					b.ReportAllocs()
					b.ResetTimer()
					var out *blstPublicKey
					for i := 0; i < b.N; i++ {
						out = functions[mode](points[i%8 : i%8+n])
						if out == nil {
							b.Fatal("nil sum")
						}
					}
					b.StopTimer()
					if !bytes.Equal(out.Serialize(), want[(b.N-1)%8]) {
						b.Fatal("timed sum")
					}
					for i := range 8 {
						check(i)
					}
				})
			}
		}
	}
}

// Actual FAV API, focused on the 512-member sync committee.
// The 500-key case also exercises uneven worker ranges and SIMD tails.
func BenchmarkBackendOptimizationFAV(b *testing.B) {
	if !avxbridge.Available() {
		b.Skip("required ISA unavailable")
	}
	f := makeBackend4Fixture(b, 520)
	before := activeBackend
	activeBackend = backendOpt
	b.Cleanup(func() { activeBackend = before })
	round, _ := strconv.Atoi(os.Getenv("OPT_BENCH_ROUND"))
	sizes := []int{500, 512}
	workers := []string{"1", "2", "4"}
	for ni := range sizes {
		n := sizes[(ni+round)%2]
		var fav [8]*Signature
		for off := range fav {
			agg := new(blstlib.P2Aggregate)
			if !agg.Aggregate(f.same[off:off+n], false) {
				b.Fatal("fixture")
			}
			fav[off] = &Signature{s: agg.ToAffine()}
		}
		for wi := range workers {
			pos := wi
			if round%2 != 0 {
				pos = 2 - wi
			}
			w := workers[(pos+round)%3]
			b.Run(fmt.Sprintf("n=%d/workers=%s", n, w), func(b *testing.B) {
				b.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", w)
				run := func(i int) bool { return fav[i].FastAggregateVerify(f.keys[i:i+n], f.message) }
				for i := range 8 {
					if !run(i) {
						b.Fatal("precheck")
					}
				}
				b.ReportAllocs()
				b.ResetTimer()
				for i := 0; i < b.N; i++ {
					if !run(i % 8) {
						b.Fatal("verification")
					}
				}
				b.StopTimer()
				for i := range 8 {
					if !run(i) {
						b.Fatal("postcheck")
					}
				}
			})
		}
	}
}
