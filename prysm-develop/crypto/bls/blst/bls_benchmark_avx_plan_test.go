//go:build linux && amd64 && !blst_disabled

package blst_test

import (
	"runtime"
	"testing"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
)

func BenchmarkAVXSplitPlan_AggregateVerify(b *testing.B) {
	const n = 128

	workers, ranges := avxbridge.BatchPlanForTesting(n)
	b.Logf("AggregateVerify n=%d gomaxprocs=%d workers=%d ranges=%v",
		n, runtime.GOMAXPROCS(0), workers, ranges)

	for b.Loop() {
	}
}

func BenchmarkAVXSplitPlan_MultipleAggregateVerify(b *testing.B) {
	const n = 128

	workers, ranges := avxbridge.MAVBatchPlanForTesting(n)
	b.Logf("MultipleAggregateVerify n=%d gomaxprocs=%d workers=%d ranges=%v",
		n, runtime.GOMAXPROCS(0), workers, ranges)

	for b.Loop() {
	}
}
