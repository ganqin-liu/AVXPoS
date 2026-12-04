//go:build linux && amd64 && !blst_disabled && !bazel && opttest

package blst

import (
	"bytes"
	"fmt"
	"testing"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/common"
	blstlib "github.com/supranational/blst/bindings/go"
)

// Paths switched to opt in the final pass (bridge4 counters 100..104):
// AggregateVerify, opt G2 decode + group check in AggregateCompressedSignatures,
// opt G1 group check in AggregatePublicKeys, opt signature group check in
// SignatureFromBytes / MultipleSignaturesFromBytes. Every result is compared
// with the avx avx backend and plain BLST on the same inputs.

func runOnBackend(t *testing.T, backend string, fn func()) {
	t.Helper()
	before := activeBackend
	if backend == backendBLST {
		activeBackend = backendBLST
	} else {
		activeBackend = selectBackend(backend, avxBackendAvailable())
		if activeBackend != backend {
			t.Fatalf("backend %s unavailable", backend)
		}
	}
	defer func() { activeBackend = before }()
	fn()
}

// On-curve points outside the prime-order subgroup (compressed, x.c1 top byte 0).
func nonSubgroupP2(t *testing.T) []byte {
	for i := 0; i < 1<<16; i++ {
		b := make([]byte, 96)
		b[0], b[47], b[95] = 0x80, byte(i), byte(i>>8)
		if p := new(blstlib.P2Affine).Uncompress(b); p != nil && !p.InG2() {
			return b
		}
	}
	t.Fatal("no G2 non-subgroup point")
	return nil
}

func nonSubgroupP1(t *testing.T) []byte {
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

func infinityBytes(n int) []byte { b := make([]byte, n); b[0] = 0xc0; return b }

func badEncoding(n int) []byte { b := make([]byte, n); b[0] = 0x80 | 0x1f; b[n-1] = 0xff; return b }

type outcome struct {
	ok  bool
	out string
}

func sigOutcome(s common.Signature, err error) outcome {
	if err != nil {
		return outcome{}
	}
	return outcome{true, fmt.Sprintf("%x", s.Marshal())}
}

func TestOptAggregateVerify(t *testing.T) {
	useBackend4ForTest(t)
	f := makeBackend4Fixture(t, 130)
	decoded := make([]*blstlib.P2Affine, len(f.sigs))
	for i, s := range f.sigs {
		decoded[i] = new(blstlib.P2Affine).Uncompress(s)
	}
	for _, workers := range []string{"1", "4"} {
		t.Run("workers"+workers, func(t *testing.T) {
			t.Setenv("PRYSM_AVX_BATCH_WORKERS", workers)
			for _, n := range []int{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 23, 24, 31, 63, 64, 65, 72, 127, 130} {
				agg := new(blstlib.P2Aggregate)
				if !agg.Aggregate(decoded[:n], false) {
					t.Fatal("fixture aggregate")
				}
				sig := &Signature{s: agg.ToAffine()}
				bad := append([][32]byte(nil), f.msgs[:n]...)
				bad[n/2][31] ^= 1
				swapped := append([]common.PublicKey(nil), f.keys[:n]...)
				if n > 1 {
					swapped[0], swapped[n-1] = swapped[n-1], swapped[0]
				}
				cases := []struct {
					keys []common.PublicKey
					msgs [][32]byte
				}{{f.keys[:n], f.msgs[:n]}, {f.keys[:n], bad}, {swapped, f.msgs[:n]}}
				for c, tc := range cases {
					var want, avx, got bool
					runOnBackend(t, backendBLST, func() { want = sig.AggregateVerify(tc.keys, tc.msgs) })
					runOnBackend(t, backendAVX, func() { avx = sig.AggregateVerify(tc.keys, tc.msgs) })
					runOnBackend(t, backendOpt, func() {
						avxbridge.OptResetTrace()
						got = sig.AggregateVerify(tc.keys, tc.msgs)
						if avxbridge.OptTrace(104) == 0 {
							t.Fatalf("n=%d case %d did not reach the opt range entry", n, c)
						}
					})
					if wantOK := c == 0 || n == 1 && c == 2; want != wantOK || avx != want || got != want {
						t.Fatalf("n=%d case %d: blst=%v avx=%v opt=%v", n, c, want, avx, got)
					}
				}
			}
		})
	}
}

func TestOptDecodeAndGroupChecks(t *testing.T) {
	useBackend4ForTest(t)
	f := makeBackend4Fixture(t, 65)
	pks := make([][]byte, len(f.keys))
	for i, k := range f.keys {
		pks[i] = k.Marshal()
	}
	badSig := map[string][]byte{"valid": nil, "infinity": infinityBytes(96), "encoding": badEncoding(96), "subgroup": nonSubgroupP2(t)}
	badPK := map[string][]byte{"valid": nil, "infinity": infinityBytes(48), "encoding": badEncoding(48), "subgroup": nonSubgroupP1(t)}
	backends := []string{backendBLST, backendAVX, backendOpt}
	avxDivergent := map[string]int{}
	defer func() { t.Logf("cases where avx differs from BLST and opt matches BLST: %v", avxDivergent) }()
	for _, workers := range []string{"1", "4"} {
		t.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", workers)
		for _, n := range []int{1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 13, 16, 17, 63, 64, 65} {
			for _, pos := range []int{0, n / 2, n - 1} {
				for _, kind := range []string{"valid", "infinity", "encoding", "subgroup"} {
					sigs := append([][]byte(nil), f.sigs[:n]...)
					keys := append([][]byte(nil), pks[:n]...)
					if kind != "valid" {
						sigs[pos], keys[pos] = badSig[kind], badPK[kind]
					}
					var agg, multi, pk [3]outcome
					var single [3]outcome
					for b, backend := range backends {
						// AggregatePublicKeys only decompresses and group-checks keys
						// that are not in pubkeyCache; start every backend from a cold
						// cache so each one validates the keys itself (counter 102).
						flushPubkeyCache()
						runOnBackend(t, backend, func() {
							avxbridge.OptResetTrace()
							agg[b] = sigOutcome(AggregateCompressedSignatures(sigs))
							ms, err := MultipleSignaturesFromBytes(sigs)
							if err == nil {
								var buf bytes.Buffer
								for _, s := range ms {
									buf.Write(s.Marshal())
								}
								multi[b] = outcome{true, fmt.Sprintf("%x", buf.Bytes())}
							}
							single[b] = sigOutcome(SignatureFromBytes(sigs[pos]))
							if p, err := AggregatePublicKeys(keys); err == nil {
								pk[b] = outcome{true, fmt.Sprintf("%x", p.Marshal())}
							}
							if backend == backendOpt && kind == "valid" &&
								(avxbridge.OptTrace(100) == 0 || avxbridge.OptTrace(101) == 0 || avxbridge.OptTrace(102) == 0 || avxbridge.OptTrace(103) == 0) {
								t.Fatalf("n=%d opt entries not reached: %d %d %d %d", n,
									avxbridge.OptTrace(100), avxbridge.OptTrace(101), avxbridge.OptTrace(102), avxbridge.OptTrace(103))
							}
						})
					}
					where := fmt.Sprintf("workers=%s n=%d pos=%d %s", workers, n, pos, kind)
					// opt must match BLST, except the inherited AVX (avx and opt)
					// rejection of an infinity signature in AggregateCompressedSignatures.
					if multi[2] != multi[0] || single[2] != single[0] || pk[2] != pk[0] ||
						(agg[2] != agg[0] && !(kind == "infinity" && agg[2] == agg[1] && !agg[2].ok)) {
						t.Fatalf("%s: opt differs from BLST: agg %v/%v multi %v/%v single %v/%v pk %v/%v", where,
							agg[2].ok, agg[0].ok, multi[2].ok, multi[0].ok, single[2].ok, single[0].ok, pk[2].ok, pk[0].ok)
					}
					// opt may differ from avx only where avx differs from BLST.
					for name, o := range map[string][3]outcome{"agg": agg, "multi": multi, "single": single, "pk": pk} {
						if o[2] != o[1] {
							if o[1] == o[0] {
								t.Fatalf("%s: %s opt differs from avx although avx matches BLST", where, name)
							}
							avxDivergent[name+"/"+kind]++
						}
					}
					if kind == "valid" && !(agg[2].ok && multi[2].ok && single[2].ok && pk[2].ok) {
						t.Fatalf("%s: valid input rejected", where)
					}
				}
			}
		}
	}
}
