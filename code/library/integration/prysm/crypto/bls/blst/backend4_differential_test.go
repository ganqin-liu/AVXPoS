//go:build linux && amd64 && !blst_disabled && !bazel && opttest

package blst

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"testing"
	"unsafe"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	blstlib "github.com/supranational/blst/bindings/go"
)

// Use identical coefficients at the native boundary and in the independent
// BLST pairing equation. Public VerifyMultipleSignatures separately exercises
// Prysm's own random coefficient generation and buffer ownership.
func backend4FixedOracle(sigs [][]byte, msgs [][32]byte, keys []blstPublicKey, coeff []byte) bool {
	ctx := blstlib.PairingCtx(true, dst)
	for i, encoded := range sigs {
		sig := new(blstlib.P2Affine).Uncompress(encoded)
		if sig == nil {
			return false
		}
		var raw [32]byte
		copy(raw[:8], coeff[i*8:i*8+8])
		scalar := new(blstlib.Scalar).FromLEndian(raw[:])
		if scalar == nil || blstlib.PairingMulNAggregatePkInG1(ctx, &keys[i], false, sig, true, scalar, 64, msgs[i][:]) != 0 {
			return false
		}
	}
	blstlib.PairingCommit(ctx)
	return blstlib.PairingFinalVerify(ctx)
}

func TestOptDifferentialLateReject(t *testing.T) {
	useBackend4ForTest(t)
	f := makeBackend4Fixture(t, 130)
	keys := make([]blstPublicKey, len(f.keys))
	coeff := make([]byte, 8*len(keys))
	for i := range keys {
		keys[i] = *f.keys[i].(*PublicKey).p
		binary.LittleEndian.PutUint64(coeff[i*8:], uint64(i+1))
	}
	nonGroup, err := hex.DecodeString("acb0124c7574f281a293f4185cad3cb22681d520917ce46665243eacb051000d8bacf75e1451870ca6b3b9e6c9d41a7b02ead2685a84188a4fafd3825daf6a989625d719ccd2d83a40101f4a453fca62878c890eca622363f9ddb8f367a91e84")
	if err != nil {
		t.Fatal(err)
	}
	if point := new(blstlib.P2Affine).Uncompress(nonGroup); point == nil || point.InG2() {
		t.Fatal("fixture must decode but fail subgroup membership")
	}
	check := func(t *testing.T, sigs [][]byte, n int, want, early bool) {
		t.Helper()
		if got := backend4FixedOracle(sigs, f.msgs[:n], keys[:n], coeff[:8*n]); got != want {
			t.Fatalf("BLST oracle=%v want=%v", got, want)
		}
		assertState := func() {
			t.Helper()
			if allocated, freed := avxbridge.OptTrace(7), avxbridge.OptTrace(8); allocated == 0 || allocated != freed {
				t.Fatalf("native contexts allocated=%d freed=%d", allocated, freed)
			}
			if early && (avxbridge.OptTrace(10) == 0 || avxbridge.OptTrace(9) != 0 || avxbridge.OptTrace(5) != 0) {
				t.Fatal("rejected range was merged/finalized or rejection not observed")
			}
		}
		avxbridge.OptResetTrace()
		if got := avxbridge.MultipleAggregateVerifyMinPkCompressedSigs4(bytes.Join(sigs, nil), unsafe.Pointer(&keys[0]), f.msgs[:n], coeff[:8*n], dst); got != want {
			t.Fatalf("fixed-coefficient backend=%v want=%v", got, want)
		}
		assertState()
		avxbridge.OptResetTrace()
		if got, err := VerifyMultipleSignatures(sigs, f.msgs[:n], f.keys[:n]); err != nil || got != want {
			t.Fatalf("public API=%v err=%v want=%v", got, err, want)
		}
		assertState()
		if !want {
			avxbridge.OptResetTrace()
			if ok, err := VerifyMultipleSignatures(f.sigs[:n], f.msgs[:n], f.keys[:n]); err != nil || !ok {
				t.Fatal("valid batch after disposal", err)
			}
			if avxbridge.OptTrace(7) != avxbridge.OptTrace(8) {
				t.Fatal("context leak after recovery")
			}
		}
	}
	for _, workers := range []string{"1", "3", "5"} {
		t.Run("workers="+workers, func(t *testing.T) {
			t.Setenv("PRYSM_AVX_BATCH_WORKERS", workers)
			for _, n := range []int{1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 127, 128, 129} {
				t.Run(fmt.Sprintf("valid/n=%d", n), func(t *testing.T) { check(t, f.sigs[:n], n, true, false) })
			}
			for _, n := range []int{9, 65, 129} {
				seen := map[int]bool{}
				for _, pos := range []int{0, 7, 8, 63, 64, n - 1} {
					if pos >= n || seen[pos] {
						continue
					}
					seen[pos] = true
					for _, c := range []struct {
						name  string
						data  []byte
						early bool
					}{
						{"decode", make([]byte, 96), true},
						{"subgroup", nonGroup, true},
						{"wrong_signature", f.sigs[(pos+1)%len(f.sigs)], false},
					} {
						t.Run(fmt.Sprintf("%s/n=%d/pos=%d", c.name, n, pos), func(t *testing.T) {
							bad := append([][]byte(nil), f.sigs[:n]...)
							bad[pos] = c.data
							check(t, bad, n, false, c.early)
						})
					}
				}
			}
		})
	}
}
