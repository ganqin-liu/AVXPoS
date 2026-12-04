//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import "github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"

func avxBackendAvailable() bool {
	return avxbridge.Available()
}
