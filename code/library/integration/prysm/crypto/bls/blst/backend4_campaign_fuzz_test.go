//go:build linux && amd64 && !blst_disabled && !bazel && opttest

package blst

// Bounded Go-native fuzzing of the opt VMS entry.
//
//   FuzzCampaignVMS       fuzzer-chosen batch size (1..247), worker count
//                         (1..8) and a per-item mutation code (valid, wrong
//                         signature, wrong message, infinity, non-subgroup,
//                         zero encoding, bit flip, wrong length, pseudo-random
//                         bytes); verdicts of the fixed-coefficient native
//                         entry and of the public API are compared with the
//                         BLST fixed-coefficient oracle; context lifecycle
//                         and the post-rejection valid retry are checked.
//   FuzzCampaignEncoding  arbitrary 96-byte encodings at a fuzzer-chosen
//                         position of a 1..8 batch: opt decode / subgroup
//                         checks vs BLST, then VMS vs the oracle.

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"os"
	"strconv"
	"sync"
	"testing"
	"unsafe"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	blstlib "github.com/supranational/blst/bindings/go"
)

const campaignFuzzMax = 248

var campaignFuzz struct {
	once     sync.Once
	f        backend4Fixture
	keys     []blstPublicKey
	coeff    []byte
	nonGroup []byte
	inf      []byte
}

func campaignFuzzSetup(tb testing.TB) {
	campaignFuzz.once.Do(func() {
		campaignFuzz.f = makeBackend4Fixture(tb, campaignFuzzMax)
		campaignFuzz.keys = make([]blstPublicKey, campaignFuzzMax)
		campaignFuzz.coeff = make([]byte, 8*campaignFuzzMax)
		for i := range campaignFuzz.keys {
			campaignFuzz.keys[i] = *campaignFuzz.f.keys[i].(*PublicKey).p
			binary.LittleEndian.PutUint64(campaignFuzz.coeff[i*8:], uint64(i+1))
		}
		var err error
		if campaignFuzz.nonGroup, err = hex.DecodeString(campaignNonGroupHex); err != nil {
			tb.Fatal(err)
		}
		campaignFuzz.inf = make([]byte, 96)
		campaignFuzz.inf[0] = 0xc0
	})
}

func campaignUseOpt(t *testing.T) {
	t.Helper()
	if !avxbridge.Available() {
		t.Skip("required ISA unavailable")
	}
	before := activeBackend
	activeBackend = selectBackend("opt", avxBackendAvailable())
	t.Cleanup(func() { activeBackend = before })
}

func xorshift(seed uint64) func() byte {
	if seed == 0 {
		seed = 0x9e3779b97f4a7c15
	}
	return func() byte {
		seed ^= seed << 13
		seed ^= seed >> 7
		seed ^= seed << 17
		return byte(seed)
	}
}

// campaignCheckBatch runs the differential + lifecycle + retry checks for one
// batch; nativeOK says whether every signature is 96 bytes (the fixed
// coefficient native entry requires it; the public API handles any length).
func campaignCheckBatch(t *testing.T, n int, sigs [][]byte, msgs [][32]byte, nativeOK bool) bool {
	t.Helper()
	fx := &campaignFuzz
	want := backend4FixedOracle(sigs, msgs, fx.keys[:n], fx.coeff[:8*n])
	if nativeOK {
		avxbridge.OptResetTrace()
		got := avxbridge.MultipleAggregateVerifyMinPkCompressedSigs4(bytes.Join(sigs, nil), unsafe.Pointer(&fx.keys[0]), msgs, fx.coeff[:8*n], dst)
		if got != want {
			t.Fatalf("native fixed-coefficient verdict=%v oracle=%v n=%d", got, want, n)
		}
		if a, b := avxbridge.OptTrace(7), avxbridge.OptTrace(8); a == 0 || a != b {
			t.Fatalf("native contexts allocated=%d freed=%d", a, b)
		}
	}
	avxbridge.OptResetTrace()
	api, err := VerifyMultipleSignatures(sigs, msgs, fx.f.keys[:n])
	if err != nil || api != want {
		t.Fatalf("public API opt=%v err=%v oracle=%v n=%d", api, err, want, n)
	}
	if a, b := avxbridge.OptTrace(7), avxbridge.OptTrace(8); a != b {
		t.Fatalf("public API contexts allocated=%d freed=%d", a, b)
	}
	if !want {
		avxbridge.OptResetTrace()
		ok, err := VerifyMultipleSignatures(fx.f.sigs[:n], fx.f.msgs[:n], fx.f.keys[:n])
		if err != nil || !ok || avxbridge.OptTrace(7) != avxbridge.OptTrace(8) {
			t.Fatalf("valid batch after rejection ok=%v err=%v", ok, err)
		}
	}
	return want
}

func FuzzCampaignVMS(f *testing.F) {
	campaignFuzzSetup(f)
	f.Add([]byte{0, 0, 0})
	f.Add([]byte{7, 0, 3, 0, 0, 0, 0, 8, 0, 0, 0})
	f.Add([]byte{16, 0, 7, 9, 10, 11, 12, 13, 14, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0})
	f.Add([]byte{40, 1, 2, 0xd3, 0x1b, 0x2c, 0xaf})
	f.Add(bytes.Repeat([]byte{0x3f}, 64))
	f.Fuzz(func(t *testing.T, data []byte) {
		if len(data) < 3 {
			return
		}
		campaignUseOpt(t)
		fx := &campaignFuzz
		n := 1 + int(data[0])%48
		if data[1]&1 == 1 {
			n = 48 + int(data[1])%200
		}
		w := 1 + int(data[2])%8
		os.Setenv("PRYSM_AVX_BATCH_WORKERS", strconv.Itoa(w))
		sigs := make([][]byte, n)
		msgs := append([][32]byte(nil), fx.f.msgs[:n]...)
		nativeOK := true
		rnd := xorshift(binary.LittleEndian.Uint64(append(append([]byte(nil), data...), make([]byte, 8)...)))
		for i := 0; i < n; i++ {
			op := byte(0)
			if 3+i < len(data) {
				op = data[3+i]
			}
			sig := fx.f.sigs[i]
			switch op & 0x0f {
			case 8:
				sig = fx.f.sigs[(i+1+int(op>>4))%len(fx.f.sigs)]
			case 9:
				msgs[i][int(op>>4)%32] ^= 1 << (op >> 4 % 8)
			case 10:
				sig = fx.inf
			case 11:
				sig = fx.nonGroup
			case 12:
				sig = make([]byte, 96)
			case 13:
				sig = append([]byte(nil), sig...)
				sig[int(op>>4)*7%96] ^= 1 << (op >> 4 % 8)
			case 14:
				if op&0x10 != 0 {
					sig = sig[:95]
				} else {
					sig = append(append([]byte(nil), sig...), 0)
				}
				nativeOK = false
			case 15:
				sig = make([]byte, 96)
				for j := range sig {
					sig[j] = rnd()
				}
				sig[0] = sig[0]&0x1f | 0x80 | (op & 0x60)
			}
			sigs[i] = sig
		}
		campaignCheckBatch(t, n, sigs, msgs, nativeOK)
	})
}

func FuzzCampaignEncoding(f *testing.F) {
	campaignFuzzSetup(f)
	f.Add(append(append([]byte(nil), campaignFuzz.f.sigs[0]...), 7, 3, 0))
	f.Add(append(append([]byte(nil), campaignFuzz.inf...), 0, 0, 0))
	f.Add(append(append([]byte(nil), campaignFuzz.nonGroup...), 4, 2, 0))
	f.Add(make([]byte, 99))
	f.Fuzz(func(t *testing.T, data []byte) {
		campaignUseOpt(t)
		fx := &campaignFuzz
		enc := make([]byte, 96)
		copy(enc, data)
		n, pos, mode := 1, 0, byte(0)
		if len(data) > 96 {
			n = 1 + int(data[96])%8
		}
		if len(data) > 97 {
			pos = int(data[97]) % n
		}
		if len(data) > 98 {
			mode = data[98]
		}
		// Decode + subgroup checks: opt batch entries vs BLST, bitwise output.
		var in [8][96]byte
		var out, ref [8]blstlib.P2Affine
		refOK := true
		for i := 0; i < n; i++ {
			src := fx.f.sigs[i]
			if i == pos {
				src = enc
			}
			copy(in[i][:], src)
			p := new(blstlib.P2Affine).Uncompress(src)
			if p == nil {
				refOK = false
			} else {
				ref[i] = *p
			}
		}
		got := avxbridge.P2UncompressUpTo8Opt(unsafe.Pointer(&in[0][0]), n, unsafe.Pointer(&out[0]))
		if got != refOK {
			t.Fatalf("opt decode=%v BLST decode=%v n=%d pos=%d enc=%x", got, refOK, n, pos, enc)
		}
		if refOK {
			allGroup := true
			for i := 0; i < n; i++ {
				if !out[i].Equals(&ref[i]) {
					t.Fatalf("opt decode output differs at %d: %x", i, enc)
				}
				var zero blstlib.P2Affine
				if !ref[i].InG2() || ref[i].Equals(&zero) {
					allGroup = false
				}
			}
			if g := avxbridge.P2AffinesGroupcheckOpt(unsafe.Pointer(&out[0]), n); g != allGroup {
				t.Fatalf("opt groupcheck=%v BLST=%v enc=%x", g, allGroup, enc)
			}
			var zero blstlib.P2Affine
			wantSig := ref[pos].Equals(&zero) || ref[pos].InG2()
			if s := avxbridge.P2SigInGroupOpt(unsafe.Pointer(&out[pos])); s != wantSig {
				t.Fatalf("opt sig-in-group=%v BLST SigValidate(false)=%v enc=%x", s, wantSig, enc)
			}
		}
		// VMS with the encoding (possibly with a wrong length) at pos.
		os.Setenv("PRYSM_AVX_BATCH_WORKERS", strconv.Itoa(1+int(mode>>4)%4))
		sigs := append([][]byte(nil), fx.f.sigs[:n]...)
		msgs := append([][32]byte(nil), fx.f.msgs[:n]...)
		nativeOK := true
		switch mode & 3 {
		case 0:
			sigs[pos] = enc
		case 1:
			sigs[pos] = enc[:95]
			nativeOK = false
		case 2:
			sigs[pos] = append(append([]byte(nil), enc...), data[0])
			nativeOK = false
		case 3:
			sigs[pos] = enc
			msgs[pos][0] ^= 1
		}
		campaignCheckBatch(t, n, sigs, msgs, nativeOK)
	})
}
