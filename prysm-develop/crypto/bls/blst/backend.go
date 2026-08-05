//go:build ((linux && amd64) || (linux && arm64) || (darwin && amd64) || (darwin && arm64) || (windows && amd64)) && !blst_disabled

package blst

import (
	"os"
	"strings"
)

const backendEnv = "PRYSM_BLS_BACKEND"

const (
	backendBLST = "blst"
	backendAVX  = "avx"
)

var activeBackend = detectBackend()

func detectBackend() string {
	return selectBackend(os.Getenv(backendEnv), avxBackendAvailable())
}

// selectBackend keeps backend choice safe when a binary built with the native
// AVX bridge is deployed on a host without its required CPU or OS support.
func selectBackend(requested string, avxAvailable bool) string {
	backend := strings.ToLower(strings.TrimSpace(requested))
	if backend != backendAVX || !avxAvailable {
		return backendBLST
	}
	return backendAVX
}

func useAVXBackend() bool {
	return activeBackend == backendAVX
}

// ActiveBackend returns the currently selected BLS verification backend.
func ActiveBackend() string {
	return activeBackend
}
