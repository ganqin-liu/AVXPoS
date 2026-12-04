//go:build linux && amd64 && !blst_disabled && !bazel && opttest

package blst

import (
	"bytes"
	"testing"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	blstlib "github.com/supranational/blst/bindings/go"
)

func TestOptProjectiveFAV(t *testing.T) {
	useBackend4ForTest(t)
	f := makeBackend4Fixture(t, 512)
	encoded := f.keys[0].Marshal()
	encoded[0] ^= 0x20
	negative, err := PublicKeyFromBytes(encoded)
	if err != nil {
		t.Fatal(err)
	}
	for _, n := range []int{499, 500, 501, 512} {
		for scenario := 0; scenario < 5; scenario++ {
			points := make([]blstPublicKey, n)
			ptrs := make([]*blstlib.P1Affine, n)
			for i := range points {
				points[i] = *f.keys[i].(*PublicKey).p
				switch scenario {
				case 1, 2:
					points[i] = *f.keys[0].(*PublicKey).p
					if (scenario == 1 && i%2 == 1) || (scenario == 2 && i >= n/2) {
						points[i] = *negative.(*PublicKey).p
					}
				case 3:
					points[i] = blstPublicKey{}
				case 4:
					if i < n/2 {
						points[i] = *f.keys[0].(*PublicKey).p
						if i%2 == 1 {
							points[i] = *negative.(*PublicKey).p
						}
					}
				}
				ptrs[i] = &points[i]
			}
			oracle := new(blstlib.P1Aggregate)
			if !oracle.Aggregate(ptrs, false) {
				t.Fatal("oracle aggregation")
			}
			want := oracle.ToAffine().Serialize()
			for _, workers := range []string{"1", "2", "3", "4"} {
				t.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", workers)
				for _, aggregate := range []func([]blstPublicKey) *blstPublicKey{aggregateP1AffineValuesForFAV4Affine, aggregateP1AffineValuesForFAV4Projective} {
					got := aggregate(points)
					if got == nil || !bytes.Equal(got.Serialize(), want) {
						t.Fatalf("n=%d scenario=%d workers=%s", n, scenario, workers)
					}
					if avxbridge.OptLiveAccumulators() != 0 {
						t.Fatal("live C accumulator after result")
					}
				}
			}
		}
	}
	// Force one parallel constructor to fail while other workers still run.
	// Every state must be freed before the API returns its cached input buffer.
	t.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", "4")
	agg := new(blstlib.P2Aggregate)
	if !agg.Aggregate(f.same[:500], false) {
		t.Fatal("signature fixture")
	}
	sig := &Signature{s: agg.ToAffine()}
	for i := 0; i < 12; i++ {
		avxbridge.OptFailNextAccumulator()
		if sig.FastAggregateVerify(f.keys[:500], f.message) {
			t.Fatal("allocation failure accepted")
		}
		if avxbridge.OptLiveAccumulators() != 0 {
			t.Fatal("state leaked after failure")
		}
		if !sig.FastAggregateVerify(f.keys[:500], f.message) {
			t.Fatal("pool reuse after failure")
		}
		if avxbridge.OptLiveAccumulators() != 0 {
			t.Fatal("state leaked after success")
		}
	}
}
