//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"os"
	"testing"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	blstlib "github.com/supranational/blst/bindings/go"
)

// Run the production ELF under CPU emulation. The selected backend is decided
// at startup from real emulated CPUID/XCR0; no test overrides replace the gate.
func TestBackendFinalRuntimeFallback(t *testing.T) {
	if os.Getenv("OPT_EXPECT_FALLBACK") != "1" {
		t.Skip("unsupported-ISA subprocess only")
	}
	if os.Getenv("PRYSM_BLS_BACKEND") != backendOpt || ActiveBackend() != backendBLST || avxbridge.Available() {
		t.Fatalf("requested=%s selected=%s available=%v", os.Getenv("PRYSM_BLS_BACKEND"), ActiveBackend(), avxbridge.Available())
	}
	f := makeBackend4Fixture(t, 9)
	sig, err := SignatureFromBytes(f.sigs[0])
	if err != nil || !sig.Verify(f.keys[0], f.msgs[0][:]) {
		t.Fatal("fallback Single", err)
	}
	agg := new(blstlib.P2Aggregate)
	if !agg.Aggregate(f.same, false) || !(&Signature{s: agg.ToAffine()}).FastAggregateVerify(f.keys, f.message) {
		t.Fatal("fallback FAV")
	}
	if ok, err := VerifyMultipleSignatures(f.sigs, f.msgs, f.keys); !ok || err != nil {
		t.Fatal("fallback VMS", err)
	}
}
