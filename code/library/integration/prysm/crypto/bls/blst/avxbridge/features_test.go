//go:build linux && amd64 && !blst_disabled

package avxbridge

import (
	"github.com/klauspost/cpuid/v2"
	"testing"
)

func TestRequiredFeatures(t *testing.T) {
	if !supportsRequiredAVX512(func(cpuid.FeatureID) bool { return true }) {
		t.Fatal("complete feature set rejected")
	}
	for _, missing := range requiredAVX512Features {
		if supportsRequiredAVX512(func(f cpuid.FeatureID) bool { return f != missing }) {
			t.Fatalf("missing feature %v accepted", missing)
		}
	}
}
