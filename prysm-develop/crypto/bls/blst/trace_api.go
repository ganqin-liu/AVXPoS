//go:build ((linux && amd64) || (linux && arm64) || (darwin && amd64) || (darwin && arm64) || (windows && amd64)) && !blst_disabled

package blst

import (
	"time"

	blstrace "github.com/OffchainLabs/prysm/v7/crypto/bls/trace"
)

func beginBLSAPICall(api string, items, publicKeys int) func(bool, error) {
	if !blstrace.Enabled() {
		return nil
	}
	started := time.Now()
	return func(valid bool, err error) {
		blstrace.Emit(blstrace.Event{
			Kind:       "bls_api",
			API:        api,
			Backend:    ActiveBackend(),
			Source:     "client_call",
			Items:      items,
			PublicKeys: publicKeys,
			DurationNS: time.Since(started).Nanoseconds(),
			Outcome:    blstrace.Outcome(valid, err),
			ErrorClass: blstrace.ErrorClass(err),
		})
	}
}
