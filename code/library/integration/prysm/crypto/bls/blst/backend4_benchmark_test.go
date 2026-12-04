//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"fmt"
	"os"
	"strconv"
	"testing"
	"time"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/common"
	blstlib "github.com/supranational/blst/bindings/go"
)

// This file needs no opttest tag: the measured ELF has production C bridges,
// with neither atomic path counters nor E-prime probe helpers.
func BenchmarkBackendFinal(b *testing.B) {
	if !avxbridge.Available() {
		b.Skip("required ISA unavailable")
	}
	f := makeBackend4Fixture(b, 1032)
	sizes := []int{1, 2, 3, 4, 5, 6, 7, 8, 9, 16, 32, 64, 65, 128, 256, 512, 1024}
	backends := []string{backendBLST, backendAVX, backendOpt}
	round, _ := strconv.Atoi(os.Getenv("OPT_BENCH_ROUND"))
	before := activeBackend
	b.Cleanup(func() { activeBackend = before })
	var singles [8]common.Signature
	for i := range singles {
		var err error
		singles[i], err = SignatureFromBytes(f.sigs[i])
		if err != nil {
			b.Fatal(err)
		}
	}
	for _, workers := range []string{"1", "4"} {
		b.Run("workers="+workers, func(b *testing.B) {
			b.Setenv("PRYSM_AVX_BATCH_WORKERS", workers)
			b.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", workers)
			for wi := range sizes {
				n := sizes[(wi*5+round)%len(sizes)]
				var fav [8]*Signature
				for off := range fav {
					agg := new(blstlib.P2Aggregate)
					if !agg.Aggregate(f.same[off:off+n], false) {
						b.Fatal("fixture aggregation")
					}
					fav[off] = &Signature{s: agg.ToAffine()}
				}
				for oi, operation := range []string{"Single", "FAV", "VMS"} {
					if operation == "Single" && (n != 1 || workers != "1") {
						continue
					}
					b.Run(fmt.Sprintf("%s/n=%d", operation, n), func(b *testing.B) {
						for j := range backends {
							pos := j
							if round%2 != 0 {
								pos = len(backends) - 1 - j
							}
							backend := backends[(round+wi+oi+pos)%len(backends)]
							b.Run(backend, func(b *testing.B) {
								activeBackend = backend
								run := func(off int) bool {
									switch operation {
									case "Single":
										return singles[off].Verify(f.keys[off], f.msgs[off][:])
									case "FAV":
										return fav[off].FastAggregateVerify(f.keys[off:off+n], f.message)
									default:
										ok, err := VerifyMultipleSignatures(f.sigs[off:off+n], f.msgs[off:off+n], f.keys[off:off+n])
										return ok && err == nil
									}
								}
								for off := range 8 {
									if !run(off) {
										b.Fatal("warmup verification failed")
									}
								}
								b.ReportAllocs()
								b.ResetTimer()
								for i := 0; i < b.N; i++ {
									if !run(i % 8) {
										b.Fatal("timed verification failed")
									}
								}
								b.StopTimer()
								for off := range 8 {
									if !run(off) {
										b.Fatal("postcheck verification failed")
									}
								}
							})
						}
					})
				}
			}
		})
	}
}

// A fresh subprocess measures the first API call and the immediately following
// call. This includes pool and runtime setup.
func TestBackendFinalCold(t *testing.T) {
	if os.Getenv("OPT_BENCH_COLD") != "1" {
		t.Skip("cold benchmark subprocess only")
	}
	if !avxbridge.Available() {
		t.Skip("required ISA unavailable")
	}
	f := makeBackend4Fixture(t, 64)
	var elapsed [2]int64
	for i := range elapsed {
		start := time.Now()
		ok, err := VerifyMultipleSignatures(f.sigs, f.msgs, f.keys)
		elapsed[i] = time.Since(start).Nanoseconds()
		if !ok || err != nil {
			t.Fatal("cold verification", err)
		}
	}
	fmt.Printf("COLD_BACKEND %s %d %d\n", ActiveBackend(), elapsed[0], elapsed[1])
}
