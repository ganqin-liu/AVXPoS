//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"sync"
	"unsafe"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
)

// Keep each worker's unfurled native lanes until all ranges have completed.
// Complete projective merge precedes the sole fold and affine normalization.
func aggregateP1AffineValuesForFAV4(points []blstPublicKey) *blstPublicKey {
	return aggregateP1AffineValuesForFAV4Projective(points)
}

func aggregateP1AffineValuesForFAV4Projective(points []blstPublicKey) *blstPublicKey {
	if len(points) == 0 || !avxbridge.Available() {
		return nil
	}
	workers := chooseFastAggregateVerifyWorkers(len(points))
	if workers < 1 {
		workers = 1
	}
	if workers > len(points) {
		workers = len(points)
	}
	// A single range already has one normalization and needs no C heap state.
	if workers == 1 {
		var out blstPublicKey
		if !avxbridge.SumP1Affine4(unsafe.Pointer(&points[0]), len(points), unsafe.Pointer(&out)) {
			return nil
		}
		return &out
	}
	partials := make([]*avxbridge.P1Accumulator4, workers)
	defer func() {
		for _, p := range partials {
			p.Free()
		}
	}()
	var wg sync.WaitGroup
	wg.Add(workers)
	for i := range workers {
		go func(i int) {
			defer wg.Done()
			start, end := len(points)*i/workers, len(points)*(i+1)/workers
			partials[i] = avxbridge.NewP1Accumulator4(unsafe.Pointer(&points[start]), end-start)
		}(i)
	}
	// Wait even if another worker failed; the caller returns points to a pool.
	wg.Wait()
	for _, p := range partials {
		if p == nil {
			return nil
		}
	}
	for stride := 1; stride < workers; stride *= 2 {
		for i := 0; i+stride < workers; i += 2 * stride {
			if !partials[i].Merge(partials[i+stride]) {
				return nil
			}
		}
	}
	var out blstPublicKey
	if !partials[0].Finish(unsafe.Pointer(&out)) {
		return nil
	}
	return &out
}

// Retained affine-partial control for focused aggregation comparisons.
func aggregateP1AffineValuesForFAV4Affine(points []blstPublicKey) *blstPublicKey {
	if len(points) == 0 || !avxbridge.Available() {
		return nil
	}
	workers := chooseFastAggregateVerifyWorkers(len(points))
	if workers < 1 {
		workers = 1
	}
	if workers > len(points) {
		workers = len(points)
	}
	partials := make([]blstPublicKey, workers)
	valid := make([]bool, workers)
	run := func(i int) {
		start, end := len(points)*i/workers, len(points)*(i+1)/workers
		valid[i] = avxbridge.SumP1Affine4(unsafe.Pointer(&points[start]), end-start, unsafe.Pointer(&partials[i]))
	}
	if workers == 1 {
		run(0)
	} else {
		var wg sync.WaitGroup
		wg.Add(workers)
		for i := range workers {
			go func(i int) { defer wg.Done(); run(i) }(i)
		}
		wg.Wait()
	}
	for _, ok := range valid {
		if !ok {
			return nil
		}
	}
	if workers == 1 {
		return &partials[0]
	}
	var out blstPublicKey
	if !avxbridge.SumP1Affine4(unsafe.Pointer(&partials[0]), len(partials), unsafe.Pointer(&out)) {
		return nil
	}
	return &out
}
