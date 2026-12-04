package blst

import (
	"testing"

	"github.com/klauspost/cpuid/v2"
)

func TestSelectBackend(t *testing.T) {
	tests := []struct {
		name      string
		requested string
		available bool
		want      string
	}{
		{name: "default", requested: "", available: true, want: backendBLST},
		{name: "explicit portable", requested: backendBLST, available: true, want: backendBLST},
		{name: "unknown backend", requested: "other", available: true, want: backendBLST},
		{name: "avx available", requested: backendAVX, available: true, want: backendAVX},
		{name: "avx unavailable", requested: backendAVX, available: false, want: backendBLST},
		{name: "opt available", requested: backendOpt, available: true, want: backendOpt},
		{name: "opt unavailable", requested: backendOpt, available: false, want: backendBLST},
		{name: "trimmed opt", requested: " OPT ", available: true, want: backendOpt},
		{name: "trimmed case-insensitive avx", requested: " AVX ", available: true, want: backendAVX},
	}

	for _, test := range tests {
		t.Run(test.name, func(t *testing.T) {
			if got := selectBackend(test.requested, test.available); got != test.want {
				t.Fatalf("selectBackend(%q, %t) = %q, want %q", test.requested, test.available, got, test.want)
			}
		})
	}
}

func TestAVXBackendAvailabilityMatchesRuntimeFeatures(t *testing.T) {
	want := cpuid.CPU.Supports(
		cpuid.AVX,
		cpuid.AVX2,
		cpuid.BMI2,
		cpuid.ADX,
		cpuid.AVX512F,
		cpuid.AVX512DQ,
		cpuid.AVX512BW,
		cpuid.AVX512VL,
		cpuid.AVX512IFMA,
	)
	if got := avxBackendAvailable(); got != want {
		t.Fatalf("avxBackendAvailable() = %t, want %t", got, want)
	}
}
