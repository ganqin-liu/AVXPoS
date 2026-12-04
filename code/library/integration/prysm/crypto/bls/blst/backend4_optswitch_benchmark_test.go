//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"fmt"
	"testing"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	blstlib "github.com/supranational/blst/bindings/go"
)

// Quick single-worker comparison of the paths switched to opt in the final
// pass: AggregateVerify, AggregateCompressedSignatures (opt decode + group
// check), AggregatePublicKeys (opt group check), SignatureFromBytes and
// MultipleSignaturesFromBytes (opt signature group check).
func BenchmarkOptSwitch(b *testing.B) {
	if !avxbridge.Available() {
		b.Skip("required ISA unavailable")
	}
	b.Setenv("PRYSM_AVX_BATCH_WORKERS", "1")
	b.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", "1")
	f := makeBackend4Fixture(b, 512)
	pks := make([][]byte, len(f.keys))
	decoded := make([]*blstlib.P2Affine, len(f.sigs))
	for i := range f.keys {
		pks[i] = f.keys[i].Marshal()
		decoded[i] = new(blstlib.P2Affine).Uncompress(f.sigs[i])
	}
	before := activeBackend
	b.Cleanup(func() { activeBackend = before })
	type op struct {
		name  string
		sizes []int
		run   func(n int) bool
	}
	aggs := map[int]*Signature{}
	for _, n := range []int{1, 2, 3, 8, 64} {
		agg := new(blstlib.P2Aggregate)
		if !agg.Aggregate(decoded[:n], false) {
			b.Fatal("fixture aggregate")
		}
		aggs[n] = &Signature{s: agg.ToAffine()}
	}
	ops := []op{
		{"AggregateVerify", []int{1, 2, 3, 8, 64}, func(n int) bool { return aggs[n].AggregateVerify(f.keys[:n], f.msgs[:n]) }},
		{"AggregateCompressedSignatures", []int{2, 3, 8, 64}, func(n int) bool { _, err := AggregateCompressedSignatures(f.sigs[:n]); return err == nil }},
		{"AggregatePublicKeys", []int{2, 8, 64, 512}, func(n int) bool { _, err := AggregatePublicKeys(pks[:n]); return err == nil }},
		{"SignatureFromBytes", []int{1}, func(int) bool { _, err := SignatureFromBytes(f.sigs[0]); return err == nil }},
		{"MultipleSignaturesFromBytes", []int{64}, func(n int) bool { _, err := MultipleSignaturesFromBytes(f.sigs[:n]); return err == nil }},
	}
	for _, o := range ops {
		for _, n := range o.sizes {
			for _, backend := range []string{backendBLST, backendAVX, backendOpt} {
				b.Run(fmt.Sprintf("%s/n=%d/%s", o.name, n, backend), func(b *testing.B) {
					if backend == backendBLST {
						activeBackend = backendBLST
					} else {
						activeBackend = selectBackend(backend, avxBackendAvailable())
					}
					if !o.run(n) {
						b.Fatal("operation failed")
					}
					b.ResetTimer()
					for i := 0; i < b.N; i++ {
						if !o.run(n) {
							b.Fatal("operation failed")
						}
					}
				})
			}
		}
	}
}
