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
	backend := strings.ToLower(strings.TrimSpace(os.Getenv(backendEnv)))
	if backend != backendAVX {
		return backendBLST
	}
	if !avxBackendAvailable() {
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
