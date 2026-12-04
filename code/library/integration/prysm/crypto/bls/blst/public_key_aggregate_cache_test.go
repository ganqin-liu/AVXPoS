//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"encoding/binary"
	"errors"
	"fmt"
	"sync"
	"testing"

	fieldparams "github.com/OffchainLabs/prysm/v7/config/fieldparams"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/common"
	blstlib "github.com/supranational/blst/bindings/go"
)

// flushPubkeyCache empties the package-level public-key cache so that a test
// can observe the uncached (decompress + subgroup check) path.
func flushPubkeyCache() {
	pubkeyCache.Resize(0)
	pubkeyCache.Resize(maxKeys)
}

// withBackendForTest runs fn with the given backend active (blst always;
// avx/opt are skipped when the native bridge is unavailable on this host).
func withBackendForTest(t testing.TB, backend string, fn func()) {
	t.Helper()
	before := activeBackend
	if backend == backendBLST {
		activeBackend = backendBLST
	} else {
		if !avxbridge.Available() {
			t.Skipf("backend %s unavailable on this host", backend)
		}
		activeBackend = selectBackend(backend, avxBackendAvailable())
		if activeBackend != backend {
			t.Fatalf("backend %s unavailable", backend)
		}
	}
	defer func() { activeBackend = before }()
	fn()
}

// aggregateKeysReferenceBLST is the independent oracle: upstream Prysm's
// blst-only semantics (length check, Uncompress, KeyValidate = infinity +
// subgroup check, P1Aggregate without further group checks), with the exact
// error values of publicKeyFromBytes, and no cache involvement.
func aggregateKeysReferenceBLST(pubs [][]byte) ([]byte, error) {
	if len(pubs) == 0 {
		return nil, errors.New("nil or empty public keys")
	}
	points := make([]*blstlib.P1Affine, 0, len(pubs))
	for _, pk := range pubs {
		if len(pk) != fieldparams.BLSPubkeyLength {
			return nil, fmt.Errorf("public key must be %d bytes", fieldparams.BLSPubkeyLength)
		}
		p := new(blstlib.P1Affine).Uncompress(pk)
		if p == nil {
			return nil, errors.New("could not unmarshal bytes into public key")
		}
		if !p.KeyValidate() {
			return nil, common.ErrInfinitePubKey
		}
		points = append(points, p)
	}
	agg := new(blstlib.P1Aggregate)
	if !agg.Aggregate(points, false) {
		return nil, errors.New("reference aggregate failed")
	}
	return agg.ToAffine().Compress(), nil
}

var (
	cacheTestKeysOnce sync.Once
	cacheTestKeys     [][]byte // 73,000 deterministic valid compressed keys
)

func cacheTestCompressedKeys(t testing.TB, n int) [][]byte {
	t.Helper()
	cacheTestKeysOnce.Do(func() {
		const total = 73_000
		cacheTestKeys = make([][]byte, total)
		var wg sync.WaitGroup
		workers := 4
		for w := 0; w < workers; w++ {
			wg.Add(1)
			go func(w int) {
				defer wg.Done()
				for i := w; i < total; i += workers {
					var raw [32]byte
					raw[1] = 0xa9 // disjoint from the backend4 fixture scalars, below the group order
					binary.BigEndian.PutUint64(raw[24:], uint64(i+1))
					sk, err := SecretKeyFromBytes(raw[:])
					if err != nil {
						panic(err)
					}
					cacheTestKeys[i] = sk.PublicKey().Marshal()
				}
			}(w)
		}
		wg.Wait()
	})
	if n > len(cacheTestKeys) {
		t.Fatalf("at most %d test keys", len(cacheTestKeys))
	}
	return cacheTestKeys[:n]
}

// On-curve G1 point outside the prime-order subgroup (compressed).
func cacheTestNonSubgroupP1(t testing.TB) []byte {
	t.Helper()
	for i := 0; i < 1<<16; i++ {
		b := make([]byte, 48)
		b[0], b[46], b[47] = 0x80, byte(i>>8), byte(i)
		if p := new(blstlib.P1Affine).Uncompress(b); p != nil && !p.InG1() {
			return b
		}
	}
	t.Fatal("no G1 non-subgroup point")
	return nil
}

func cacheTestInfinityP1() []byte { b := make([]byte, 48); b[0] = 0xc0; return b }

func cacheTestBadEncodingP1() []byte {
	b := make([]byte, 48)
	b[0] = 0x80 | 0x1f
	b[47] = 0xff
	return b
}

type aggOutcome struct {
	ok  bool
	out string // hex of the aggregate, or the error text
}

func aggOutcomeOf(b []byte, err error) aggOutcome {
	if err != nil {
		return aggOutcome{false, err.Error()}
	}
	return aggOutcome{true, fmt.Sprintf("%x", b)}
}

func cachedPointEquals(pk []byte) bool {
	cv, ok := pubkeyCache.Get(*(*[fieldparams.BLSPubkeyLength]byte)(pk))
	if !ok {
		return false
	}
	want := new(blstlib.P1Affine).Uncompress(pk)
	return want != nil && cv.(*PublicKey).p.Equals(want)
}

// TestAggregatePublicKeysCacheDifferential checks, for the blst, avx and opt
// backends, that AggregatePublicKeys on compressed keys returns exactly the
// blst-only reference (bytes or error text) for cold, warm, mixed and repeated
// cache states and for malformed, infinity, non-subgroup and wrong-length
// inputs at several positions, and that validated keys end up in pubkeyCache
// while invalid ones never do.
func TestAggregatePublicKeysCacheDifferential(t *testing.T) {
	keys := cacheTestCompressedKeys(t, 600)
	sizes := []int{1, 2, 3, 4, 5, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 100, 127, 128, 129, 255, 256, 257, 511, 512, 600}
	bad := map[string][]byte{
		"encoding": cacheTestBadEncodingP1(),
		"infinity": cacheTestInfinityP1(),
		"subgroup": cacheTestNonSubgroupP1(t),
		"short":    make([]byte, 47),
		"long":     make([]byte, 49),
		"nil":      nil,
	}
	for _, backend := range []string{backendBLST, backendAVX, backendOpt} {
		t.Run(backend, func(t *testing.T) {
			withBackendForTest(t, backend, func() {
				defer flushPubkeyCache()
				for _, workers := range []string{"1", "4"} {
					t.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", workers)
					for _, n := range sizes {
						pubs := keys[:n]
						want := aggOutcomeOf(aggregateKeysReferenceBLST(pubs))
						if !want.ok {
							t.Fatalf("reference failed: %s", want.out)
						}
						where := fmt.Sprintf("workers=%s n=%d", workers, n)
						// cold: nothing cached
						flushPubkeyCache()
						if got := aggOutcomeOf(marshalAgg(AggregatePublicKeys(pubs))); got != want {
							t.Fatalf("%s cold: got %v want %v", where, got, want)
						}
						for i, pk := range pubs {
							if !cachedPointEquals(pk) {
								t.Fatalf("%s cold: key %d not cached (or cached point differs) after AggregatePublicKeys", where, i)
							}
						}
						// warm: all cached by the previous call
						if got := aggOutcomeOf(marshalAgg(AggregatePublicKeys(pubs))); got != want {
							t.Fatalf("%s warm: got %v want %v", where, got, want)
						}
						// mixed: even positions cached through PublicKeyFromBytes, odd positions cold
						flushPubkeyCache()
						for i := 0; i < n; i += 2 {
							if _, err := PublicKeyFromBytes(pubs[i]); err != nil {
								t.Fatal(err)
							}
						}
						if got := aggOutcomeOf(marshalAgg(AggregatePublicKeys(pubs))); got != want {
							t.Fatalf("%s mixed: got %v want %v", where, got, want)
						}
						// repeated keys (cold and warm): pubs[i % 7]
						rep := make([][]byte, n)
						for i := range rep {
							rep[i] = pubs[i%7]
						}
						wantRep := aggOutcomeOf(aggregateKeysReferenceBLST(rep))
						flushPubkeyCache()
						if got := aggOutcomeOf(marshalAgg(AggregatePublicKeys(rep))); got != wantRep {
							t.Fatalf("%s repeated cold: got %v want %v", where, got, wantRep)
						}
						if got := aggOutcomeOf(marshalAgg(AggregatePublicKeys(rep))); got != wantRep {
							t.Fatalf("%s repeated warm: got %v want %v", where, got, wantRep)
						}
						// invalid key at three positions, with the other keys cold and warm
						for _, pos := range []int{0, n / 2, n - 1} {
							for kind, badKey := range bad {
								in := append([][]byte(nil), pubs...)
								in[pos] = badKey
								wantBad := aggOutcomeOf(aggregateKeysReferenceBLST(in))
								if wantBad.ok {
									t.Fatalf("reference accepted %s", kind)
								}
								for _, state := range []string{"cold", "warm"} {
									if state == "cold" {
										flushPubkeyCache()
									} else {
										for i, pk := range pubs {
											if i != pos {
												if _, err := PublicKeyFromBytes(pk); err != nil {
													t.Fatal(err)
												}
											}
										}
									}
									got := aggOutcomeOf(marshalAgg(AggregatePublicKeys(in)))
									if got != wantBad {
										t.Fatalf("%s pos=%d %s %s: got %v want %v", where, pos, kind, state, got, wantBad)
									}
									if len(badKey) == fieldparams.BLSPubkeyLength {
										if _, ok := pubkeyCache.Get(*(*[fieldparams.BLSPubkeyLength]byte)(badKey)); ok {
											t.Fatalf("%s pos=%d %s %s: invalid key was cached", where, pos, kind, state)
										}
									}
								}
							}
						}
					}
				}
			})
		})
	}
}

func marshalAgg(p common.PublicKey, err error) ([]byte, error) {
	if err != nil {
		return nil, err
	}
	return p.Marshal(), nil
}

// BenchmarkAggregatePublicKeysCached measures AggregatePublicKeys on keys that
// are already in pubkeyCache (the steady state of attestation processing) for
// the blst and opt backends, at a sync-committee-like size and at the
// per-slot attester count of mainnet (~73k).
func BenchmarkAggregatePublicKeysCached(b *testing.B) {
	keys := cacheTestCompressedKeys(b, 73_000)
	for _, n := range []int{512, 73_000} {
		for _, backend := range []string{backendBLST, backendOpt} {
			b.Run(fmt.Sprintf("n=%d/%s", n, backend), func(b *testing.B) {
				withBackendForTest(b, backend, func() {
					pubs := keys[:n]
					flushPubkeyCache()
					for _, pk := range pubs {
						if _, err := PublicKeyFromBytes(pk); err != nil {
							b.Fatal(err)
						}
					}
					if _, err := AggregatePublicKeys(pubs); err != nil {
						b.Fatal(err)
					}
					b.ResetTimer()
					for i := 0; i < b.N; i++ {
						if _, err := AggregatePublicKeys(pubs); err != nil {
							b.Fatal(err)
						}
					}
				})
			})
		}
	}
}

// BenchmarkAggregateCachedPointsPath compares the two ways of summing already
// validated affine points: blst's P1Aggregate and the AVX pointer accumulator.
func BenchmarkAggregateCachedPointsPath(b *testing.B) {
	keys := cacheTestCompressedKeys(b, 73_000)
	for _, n := range []int{512, 73_000} {
		pts := make([]*blstPublicKey, n)
		for i := range pts {
			pts[i] = new(blstlib.P1Affine).Uncompress(keys[i])
		}
		b.Run(fmt.Sprintf("n=%d/blst-P1Aggregate", n), func(b *testing.B) {
			for i := 0; i < b.N; i++ {
				agg := new(blstAggregatePublicKey)
				agg.Aggregate(pts, false)
				_ = agg.ToAffine()
			}
		})
		b.Run(fmt.Sprintf("n=%d/avx-pointer-accumulator", n), func(b *testing.B) {
			withBackendForTest(b, backendOpt, func() {
				for i := 0; i < b.N; i++ {
					if agg, handled := aggregateP1PointersWithAVX(pts, false); !handled || agg == nil {
						b.Fatal("avx accumulator failed")
					}
				}
			})
		})
	}
}
