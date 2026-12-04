//go:build linux && amd64 && !blst_disabled && !bazel && opttest

package blst

import (
	"encoding/binary"
	"fmt"
	"os"
	"os/exec"
	"sync"
	"testing"
	"unsafe"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/common"
	blstlib "github.com/supranational/blst/bindings/go"
)

func useBackend4ForTest(t *testing.T) {
	t.Helper()
	if !avxbridge.Available() {
		t.Skip("required ISA unavailable")
	}
	before := activeBackend
	activeBackend = selectBackend("opt", avxBackendAvailable())
	t.Cleanup(func() { activeBackend = before })
	if ActiveBackend() != backendOpt {
		t.Fatalf("active backend=%s", ActiveBackend())
	}
}

func TestOptEprimeABI(t *testing.T) {
	useBackend4ForTest(t)
	if result := avxbridge.OptProbeEprime(); result != 0 {
		t.Fatalf("E-prime / standard-BLST hash probe failed at %d", result)
	}
}

func TestOptProductionPaths(t *testing.T) {
	useBackend4ForTest(t)
	f := makeBackend4Fixture(t, 65)
	for _, workers := range []string{"1", "4"} {
		t.Run("workers"+workers, func(t *testing.T) {
			t.Setenv("PRYSM_AVX_BATCH_WORKERS", workers)
			t.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", workers)
			for _, n := range []int{1, 2, 3, 4, 5, 6, 7, 8, 9, 63, 64, 65} {
				t.Run(fmt.Sprint(n), func(t *testing.T) {
					sig, err := SignatureFromBytes(f.sigs[0])
					if err != nil {
						t.Fatal(err)
					}
					avxbridge.OptResetTrace()
					if !sig.Verify(f.keys[0], f.msgs[0][:]) || avxbridge.OptTrace(0) != 1 {
						t.Fatal("Single did not reach new native entry")
					}
					agg := new(blstlib.P2Aggregate)
					if !agg.Aggregate(f.same[:n], false) {
						t.Fatal("fixture aggregate")
					}
					fav := &Signature{s: agg.ToAffine()}
					avxbridge.OptResetTrace()
					if !fav.FastAggregateVerify(f.keys[:n], f.message) || avxbridge.OptTrace(0) != 1 || avxbridge.OptTrace(1) == 0 {
						t.Fatal("FAV did not reach opt sum and new Single")
					}
					avxbridge.OptResetTrace()
					ok, err := VerifyMultipleSignatures(f.sigs[:n], f.msgs[:n], f.keys[:n])
					if err != nil || !ok || avxbridge.OptTrace(3) == 0 || avxbridge.OptTrace(6) != uint64(n) || avxbridge.OptTrace(5) != 1 {
						t.Fatalf("VMS routing/result n=%d ok=%v err=%v", n, ok, err)
					}
					if workers == "1" && avxbridge.OptTrace(16+n) != 1 {
						t.Fatal("expected one whole native range")
					}
					bad := append([][32]byte(nil), f.msgs[:n]...)
					bad[n-1][0] ^= 1
					if ok, err := VerifyMultipleSignatures(f.sigs[:n], bad, f.keys[:n]); err != nil || ok {
						t.Fatal("wrong message accepted", err)
					}
				})
			}
		})
	}
}

func TestOptContracts(t *testing.T) {
	useBackend4ForTest(t)
	f := makeBackend4Fixture(t, 16)
	sig, err := SignatureFromBytes(f.sigs[0])
	if err != nil {
		t.Fatal(err)
	}
	if sig.FastAggregateVerify(nil, f.message) {
		t.Fatal("ordinary empty FAV accepted")
	}
	infBytes := make([]byte, 96)
	infBytes[0] = 0xc0
	inf, err := SignatureFromBytes(infBytes)
	if err != nil {
		t.Fatal(err)
	}
	if !inf.Eth2FastAggregateVerify(nil, f.message) || inf.FastAggregateVerify(nil, f.message) {
		t.Fatal("Eth2 empty/infinity contract")
	}
	if ok, err := VerifyMultipleSignatures(nil, nil, nil); err != nil || ok {
		t.Fatal("empty VMS contract", err)
	}
	if ok, err := VerifyMultipleSignatures(f.sigs[:2], f.msgs[:1], f.keys[:2]); err == nil || ok {
		t.Fatal("length mismatch contract")
	}
	for _, bad := range [][]byte{make([]byte, 95), make([]byte, 96), infBytes} {
		if ok, err := VerifyMultipleSignatures([][]byte{bad}, f.msgs[:1], f.keys[:1]); err != nil || ok {
			t.Fatal("invalid signature contract", err)
		}
	}
	// Cancel both within and between worker ranges. Sign-bit flips encode -P.
	pkBytes := f.keys[0].Marshal()
	pkBytes[0] ^= 0x20
	negative, err := PublicKeyFromBytes(pkBytes)
	if err != nil {
		t.Fatal(err)
	}
	for _, workers := range []string{"1", "4"} {
		t.Setenv("PRYSM_AVX_BATCH_WORKERS", workers)
		t.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", workers)
		keys := make([]common.PublicKey, 64)
		for i := range keys {
			if i < 32 {
				keys[i] = f.keys[0]
			} else {
				keys[i] = negative
			}
		}
		if inf.FastAggregateVerify(keys, f.message) {
			t.Fatal("infinity PK aggregate accepted")
		}
		values := make([]blstPublicKey, len(keys))
		for i := range values {
			values[i] = *keys[i].(*PublicKey).p
		}
		out := aggregateP1AffineValuesForFAV4(values)
		if out == nil || out.KeyValidate() {
			t.Fatal("opt cancellation failed")
		}
	}
	// Cached compressed-key construction remains valid across backend changes.
	for i := 0; i < 2; i++ {
		pk, err := PublicKeyFromBytes(f.keys[0].Marshal())
		if err != nil || !sig.Verify(pk, f.msgs[0][:]) {
			t.Fatal("cached key", err)
		}
	}
	before := activeBackend
	activeBackend = selectBackend("opt", false)
	avxbridge.OptResetTrace()
	if ActiveBackend() != backendBLST || !sig.Verify(f.keys[0], f.msgs[0][:]) || avxbridge.OptTrace(0) != 0 {
		t.Fatal("forced fallback entered new backend")
	}
	activeBackend = before
}

func TestOptContextLifetime(t *testing.T) {
	useBackend4ForTest(t)
	f := makeBackend4Fixture(t, 9)
	pk := make([]blstPublicKey, 9)
	encoded := make([]byte, 9*96)
	coeff := make([]byte, 9*8)
	for i := range pk {
		pk[i] = *f.keys[i].(*PublicKey).p
		copy(encoded[i*96:], f.sigs[i])
		binary.LittleEndian.PutUint64(coeff[i*8:], uint64(i+1))
	}
	for _, workers := range []string{"1", "4"} {
		t.Setenv("PRYSM_AVX_BATCH_WORKERS", workers)
		t.Setenv("PRYSM_AVX_AFFINE_AGG_WORKERS", workers)
		for i := 0; i < 16; i++ {
			if !avxbridge.MultipleAggregateVerifyMinPkCompressedSigs4(encoded, unsafe.Pointer(&pk[0]), f.msgs, coeff, dst) {
				t.Fatal("repeated context allocation/merge/finalverify")
			}
		}
	}
}

func TestOptParallelFailureReuse(t *testing.T) {
	useBackend4ForTest(t)
	t.Setenv("PRYSM_AVX_BATCH_WORKERS", "4")
	f := makeBackend4Fixture(t, 65)
	bad := append([][]byte(nil), f.sigs...)
	// Fail decoding in the first range while the other ranges are active.
	bad[0] = make([]byte, 96)
	for i := 0; i < 16; i++ {
		if ok, err := VerifyMultipleSignatures(bad, f.msgs, f.keys); err != nil || ok {
			t.Fatal("malformed parallel range accepted", err)
		}
		if ok, err := VerifyMultipleSignatures(f.sigs, f.msgs, f.keys); err != nil || !ok {
			t.Fatal("valid batch failed after parallel error", err)
		}
	}
}

func TestOptColdConcurrency(t *testing.T) {
	if os.Getenv("OPT_COLD_CHILD") == "1" {
		return
	}
	if !avxbridge.Available() {
		t.Skip("required ISA unavailable")
	}
	cmd := exec.Command(os.Args[0], "-test.run=^TestOptColdChild$", "-test.v")
	cmd.Env = append(os.Environ(), "OPT_COLD_CHILD=1", "PRYSM_BLS_BACKEND=opt", "PRYSM_AVX_BATCH_WORKERS=1", "GOMAXPROCS=4")
	if out, err := cmd.CombinedOutput(); err != nil {
		t.Fatalf("cold child: %v\n%s", err, out)
	} else {
		t.Log(string(out))
	}
}

func TestOptColdChild(t *testing.T) {
	if os.Getenv("OPT_COLD_CHILD") != "1" {
		t.Skip("subprocess only")
	}
	if ActiveBackend() != backendOpt {
		t.Fatal("new backend not selected")
	}
	f := makeBackend4Fixture(t, 8)
	start := make(chan struct{})
	errs := make(chan bool, 16)
	var wg sync.WaitGroup
	for i := 0; i < 16; i++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			<-start
			ok, err := VerifyMultipleSignatures(f.sigs, f.msgs, f.keys)
			errs <- ok && err == nil
		}()
	}
	close(start)
	wg.Wait()
	close(errs)
	for ok := range errs {
		if !ok {
			t.Fatal("concurrent first verification")
		}
	}
	if avxbridge.OptTrace(3) != 16 {
		t.Fatal("cold calls did not reach new backend")
	}
}
