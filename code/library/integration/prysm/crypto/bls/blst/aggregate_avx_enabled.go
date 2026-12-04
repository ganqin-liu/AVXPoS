//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"os"
	"runtime"
	"strconv"
	"sync"
	"sync/atomic"
	"unsafe"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
)

// Affine aggregation is used by FastAggregateVerify and by Prysm aggregation
// helpers. Work is issued to native add/groupcheck kernels in batches of up to
// 8 points, while the Go layer limits worker fan-out so small batches do not
// spend more time scheduling workers than doing vector work.
const (
	compressedP1Bytes = 48
	compressedP2Bytes = 96

	affineAggregateBatchSize       = 8
	affineAggregateMinWorkerPoints = 16
	fastAggregateVerifyMaxWorkers  = 4
)

// chooseAffineAggregateWorkers caps worker count by a minimum number of points
// per worker. The environment override is useful for benchmark sweeps, but it
// still cannot exceed the cap derived from the input size.
func chooseAffineAggregateWorkers(n int) int {
	if n <= 0 {
		return 1
	}
	maxWorkers := n / affineAggregateMinWorkerPoints
	if maxWorkers < 1 {
		maxWorkers = 1
	}
	if s := os.Getenv("PRYSM_AVX_AFFINE_AGG_WORKERS"); s != "" {
		if v, err := strconv.Atoi(s); err == nil {
			if v < 1 {
				return 1
			}
			if v > maxWorkers {
				return maxWorkers
			}
			return v
		}
	}
	workers := runtime.GOMAXPROCS(0)
	if workers > maxWorkers {
		workers = maxWorkers
	}
	if workers < 1 {
		workers = 1
	}
	return workers
}

// FastAggregateVerify performs one public-key aggregation followed by one
// verification. The worker cap avoids over-parallelizing the aggregation phase
// on inputs such as sync committee batches.
func chooseFastAggregateVerifyWorkers(n int) int {
	workers := chooseAffineAggregateWorkers(n)
	if workers > fastAggregateVerifyMaxWorkers {
		return fastAggregateVerifyMaxWorkers
	}
	return workers
}

func affineAggregateDynamicStart(n, workers int) int {
	start := workers * affineAggregateMinWorkerPoints
	if start > n {
		return n
	}
	return start
}

// forAffineAggregateWorkerBatches gives each worker a small deterministic
// prefix and then uses a shared counter for the remaining 8-point batches. This
// keeps startup overhead bounded while still balancing uneven tails.
func forAffineAggregateWorkerBatches(workerID int, n int, next *atomic.Uint32, valid *atomic.Int32, fn func(start int, count int) bool) bool {
	processRange := func(start int, end int) bool {
		for start < end {
			if valid.Load() <= 0 {
				return false
			}
			count := affineAggregateBatchSize
			if remaining := end - start; remaining < count {
				count = remaining
			}
			if count <= 0 || !fn(start, count) {
				return false
			}
			start += count
		}
		return true
	}

	baseStart := workerID * affineAggregateMinWorkerPoints
	if baseStart < n {
		baseEnd := baseStart + affineAggregateMinWorkerPoints
		if baseEnd > n {
			baseEnd = n
		}
		if !processRange(baseStart, baseEnd) {
			return false
		}
	}

	for valid.Load() > 0 {
		start := int(next.Add(affineAggregateBatchSize)) - affineAggregateBatchSize
		if start >= n {
			break
		}
		end := start + affineAggregateBatchSize
		if end > n {
			end = n
		}
		if !fn(start, end-start) {
			return false
		}
	}
	return valid.Load() > 0
}

func useFastP2Uncompress() bool {
	return os.Getenv("PRYSM_AVX_P2_UNCOMPRESS_FAST") == "1"
}

// mergeP1AccumulatorsTree combines worker-local native accumulators pairwise.
// The tree shape keeps the final merge from becoming a long serial tail after
// the parallel batch-add phase.
func mergeP1AccumulatorsTree(accs []*avxbridge.P1Accumulator) (*avxbridge.P1Accumulator, bool) {
	if len(accs) == 0 {
		return nil, true
	}

	for len(accs) > 1 {
		pairs := len(accs) / 2
		if pairs != 0 {
			var valid atomic.Int32
			var wg sync.WaitGroup

			valid.Store(1)
			wg.Add(pairs)
			for i := 0; i < pairs; i++ {
				left := accs[i*2]
				right := accs[i*2+1]
				go func() {
					defer wg.Done()
					if valid.Load() == 0 {
						return
					}
					if left == nil || right == nil || !left.Merge(right) {
						valid.Store(0)
					}
				}()
			}
			wg.Wait()
			if valid.Load() == 0 {
				for _, acc := range accs {
					if acc != nil {
						acc.Free()
					}
				}
				return nil, false
			}
			for i := 0; i < pairs; i++ {
				accs[i*2+1].Free()
			}
		}

		next := accs[:0]
		for i := 0; i+1 < len(accs); i += 2 {
			next = append(next, accs[i])
		}
		if len(accs)&1 != 0 {
			next = append(next, accs[len(accs)-1])
		}
		accs = next
	}

	return accs[0], true
}

// mergeP2AccumulatorsTree mirrors the P1 merge logic for signature-side
// accumulators.
func mergeP2AccumulatorsTree(accs []*avxbridge.P2Accumulator) (*avxbridge.P2Accumulator, bool) {
	if len(accs) == 0 {
		return nil, true
	}

	for len(accs) > 1 {
		pairs := len(accs) / 2
		if pairs != 0 {
			var valid atomic.Int32
			var wg sync.WaitGroup

			valid.Store(1)
			wg.Add(pairs)
			for i := 0; i < pairs; i++ {
				left := accs[i*2]
				right := accs[i*2+1]
				go func() {
					defer wg.Done()
					if valid.Load() == 0 {
						return
					}
					if left == nil || right == nil || !left.Merge(right) {
						valid.Store(0)
					}
				}()
			}
			wg.Wait()
			if valid.Load() == 0 {
				for _, acc := range accs {
					if acc != nil {
						acc.Free()
					}
				}
				return nil, false
			}
			for i := 0; i < pairs; i++ {
				accs[i*2+1].Free()
			}
		}

		next := accs[:0]
		for i := 0; i+1 < len(accs); i += 2 {
			next = append(next, accs[i])
		}
		if len(accs)&1 != 0 {
			next = append(next, accs[len(accs)-1])
		}
		accs = next
	}

	return accs[0], true
}

func mergeP1AccumulatorResults(results <-chan p1AccumResult, workers int) (*blstPublicKey, bool) {
	accs := make([]*avxbridge.P1Accumulator, 0, workers)
	ok := true
	nonEmpty := false
	for range workers {
		res := <-results
		if res.acc != nil {
			if res.ok && res.nonEmpty {
				nonEmpty = true
				accs = append(accs, res.acc)
			} else {
				res.acc.Free()
				if !res.ok {
					ok = false
				}
			}
			continue
		}
		if !res.ok {
			ok = false
		}
	}
	if !ok || !nonEmpty {
		for _, acc := range accs {
			acc.Free()
		}
		return nil, true
	}

	merged, ok := mergeP1AccumulatorsTree(accs)
	if !ok || merged == nil {
		return nil, true
	}
	defer merged.Free()

	var out blstPublicKey
	if !merged.ToAffine(unsafe.Pointer(&out)) {
		return nil, true
	}
	return &out, true
}

func mergeP2AccumulatorResults(results <-chan p2AccumResult, workers int) (*blstSignature, bool) {
	accs := make([]*avxbridge.P2Accumulator, 0, workers)
	ok := true
	nonEmpty := false
	for range workers {
		res := <-results
		if res.acc != nil {
			if res.ok && res.nonEmpty {
				nonEmpty = true
				accs = append(accs, res.acc)
			} else {
				res.acc.Free()
				if !res.ok {
					ok = false
				}
			}
			continue
		}
		if !res.ok {
			ok = false
		}
	}
	if !ok || !nonEmpty {
		for _, acc := range accs {
			acc.Free()
		}
		return nil, true
	}

	merged, ok := mergeP2AccumulatorsTree(accs)
	if !ok || merged == nil {
		return nil, true
	}
	defer merged.Free()

	var out blstSignature
	if !merged.ToAffine(unsafe.Pointer(&out)) {
		return nil, true
	}
	return &out, true
}

type p1AccumResult struct {
	acc      *avxbridge.P1Accumulator
	ok       bool
	nonEmpty bool
}

type p2AccumResult struct {
	acc      *avxbridge.P2Accumulator
	ok       bool
	nonEmpty bool
}

func aggregateP1AffineValuesWithAVX(points []blstPublicKey, groupcheck bool) (*blstPublicKey, bool) {
	return aggregateP1AffineValuesWithAVXWorkers(points, groupcheck, chooseAffineAggregateWorkers(len(points)))
}

func aggregateP1AffineValuesForFAVWithAVX(points []blstPublicKey, groupcheck bool) (*blstPublicKey, bool) {
	return aggregateP1AffineValuesWithAVXWorkers(points, groupcheck, chooseFastAggregateVerifyWorkers(len(points)))
}

func aggregateP1AffineValuesWithAVXWorkers(points []blstPublicKey, groupcheck bool, workers int) (*blstPublicKey, bool) {
	if !useAVXBackend() || !avxbridge.Available() || len(points) == 0 {
		return nil, false
	}
	if workers < 1 {
		workers = 1
	}
	if workers > len(points) {
		workers = len(points)
	}

	results := make(chan p1AccumResult, workers)
	var next atomic.Uint32
	var valid atomic.Int32
	next.Store(uint32(affineAggregateDynamicStart(len(points), workers)))
	valid.Store(1)

	for workerID := 0; workerID < workers; workerID++ {
		workerID := workerID
		go func() {
			acc := avxbridge.NewP1Accumulator()
			if acc == nil {
				valid.Store(0)
				results <- p1AccumResult{ok: false}
				return
			}

			nonEmpty := false
			ok := forAffineAggregateWorkerBatches(workerID, len(points), &next, &valid, func(start int, count int) bool {
				base := unsafe.Pointer(&points[start])

				if groupcheck && !avxbridge.P1AffinesGroupcheckBatch8(base, count) {
					return false
				}
				if !acc.AddAffinesBatch8(base, count) {
					return false
				}
				nonEmpty = true
				return true
			})
			if !ok {
				valid.Store(0)
				acc.Free()
				results <- p1AccumResult{ok: false}
				return
			}
			results <- p1AccumResult{acc: acc, ok: true, nonEmpty: nonEmpty}
		}()
	}

	return mergeP1AccumulatorResults(results, workers)
}

func aggregateP2AffineValuesWithAVX(points []blstSignature, groupcheck bool) (*blstSignature, bool) {
	if !useAVXBackend() || !avxbridge.Available() || len(points) == 0 {
		return nil, false
	}

	workers := chooseAffineAggregateWorkers(len(points))
	results := make(chan p2AccumResult, workers)
	var next atomic.Uint32
	var valid atomic.Int32
	next.Store(uint32(affineAggregateDynamicStart(len(points), workers)))
	valid.Store(1)

	for workerID := 0; workerID < workers; workerID++ {
		workerID := workerID
		go func() {
			acc := avxbridge.NewP2Accumulator()
			if acc == nil {
				valid.Store(0)
				results <- p2AccumResult{ok: false}
				return
			}

			nonEmpty := false
			ok := forAffineAggregateWorkerBatches(workerID, len(points), &next, &valid, func(start int, count int) bool {
				base := unsafe.Pointer(&points[start])

				if groupcheck && !avxbridge.P2AffinesGroupcheckBatch8(base, count) {
					return false
				}
				if !acc.AddAffinesBatch8(base, count) {
					return false
				}
				nonEmpty = true
				return true
			})
			if !ok {
				valid.Store(0)
				acc.Free()
				results <- p2AccumResult{ok: false}
				return
			}
			results <- p2AccumResult{acc: acc, ok: true, nonEmpty: nonEmpty}
		}()
	}

	return mergeP2AccumulatorResults(results, workers)
}

func aggregateP1PointersWithAVX(points []*blstPublicKey, groupcheck bool) (*blstPublicKey, bool) {
	if !useAVXBackend() || !avxbridge.Available() || len(points) == 0 {
		return nil, false
	}

	workers := chooseAffineAggregateWorkers(len(points))
	results := make(chan p1AccumResult, workers)
	var next atomic.Uint32
	var valid atomic.Int32
	next.Store(uint32(affineAggregateDynamicStart(len(points), workers)))
	valid.Store(1)

	for workerID := 0; workerID < workers; workerID++ {
		workerID := workerID
		go func() {
			acc := avxbridge.NewP1Accumulator()
			var batch [8]blstPublicKey

			if acc == nil {
				valid.Store(0)
				results <- p1AccumResult{ok: false}
				return
			}

			nonEmpty := false
			ok := forAffineAggregateWorkerBatches(workerID, len(points), &next, &valid, func(start int, count int) bool {
				for i := 0; i < count; i++ {
					if points[start+i] == nil {
						return false
					}
					batch[i] = *points[start+i]
				}

				base := unsafe.Pointer(&batch[0])
				if groupcheck && !avxbridge.P1AffinesGroupcheckBatch8(base, count) {
					return false
				}
				if !acc.AddAffinesBatch8(base, count) {
					return false
				}
				nonEmpty = true
				return true
			})
			if !ok {
				valid.Store(0)
				acc.Free()
				results <- p1AccumResult{ok: false}
				return
			}
			results <- p1AccumResult{acc: acc, ok: true, nonEmpty: nonEmpty}
		}()
	}

	return mergeP1AccumulatorResults(results, workers)
}

func aggregateP2PointersWithAVX(points []*blstSignature, groupcheck bool) (*blstSignature, bool) {
	if !useAVXBackend() || !avxbridge.Available() || len(points) == 0 {
		return nil, false
	}

	workers := chooseAffineAggregateWorkers(len(points))
	results := make(chan p2AccumResult, workers)
	var next atomic.Uint32
	var valid atomic.Int32
	next.Store(uint32(affineAggregateDynamicStart(len(points), workers)))
	valid.Store(1)

	for workerID := 0; workerID < workers; workerID++ {
		workerID := workerID
		go func() {
			acc := avxbridge.NewP2Accumulator()
			var batch [8]blstSignature

			if acc == nil {
				valid.Store(0)
				results <- p2AccumResult{ok: false}
				return
			}

			nonEmpty := false
			ok := forAffineAggregateWorkerBatches(workerID, len(points), &next, &valid, func(start int, count int) bool {
				for i := 0; i < count; i++ {
					if points[start+i] == nil {
						return false
					}
					batch[i] = *points[start+i]
				}

				base := unsafe.Pointer(&batch[0])
				if groupcheck && !avxbridge.P2AffinesGroupcheckBatch8(base, count) {
					return false
				}
				if !acc.AddAffinesBatch8(base, count) {
					return false
				}
				nonEmpty = true
				return true
			})
			if !ok {
				valid.Store(0)
				acc.Free()
				results <- p2AccumResult{ok: false}
				return
			}
			results <- p2AccumResult{acc: acc, ok: true, nonEmpty: nonEmpty}
		}()
	}

	return mergeP2AccumulatorResults(results, workers)
}

// uncompressP1MissesWithAVX decompresses and subgroup-checks the compressed
// public keys pubs[i], i in misses, that AggregatePublicKeys did not find in
// pubkeyCache. Batches of up to 8 keys go through the AVX decompression kernel
// and the group check (opt kernels on opt, batch check on avx); every validated
// point is stored in out[i] and, once all misses are valid, inserted into
// pubkeyCache from the calling goroutine like publicKeyFromBytes does, so later
// calls hit the cache. handled is false when
// the AVX backend is not in use; ok is false when any key has the wrong
// length, a malformed encoding, is the point at infinity or lies outside the
// subgroup (the caller then reports the error through publicKeyFromBytes).
func uncompressP1MissesWithAVX(pubs [][]byte, misses []int, out []*blstPublicKey) (handled bool, ok bool) {
	if !useAVXBackend() || !avxbridge.Available() || len(misses) == 0 {
		return false, false
	}

	n := len(misses)
	workers := chooseAffineAggregateWorkers(n)
	var next atomic.Uint32
	var valid atomic.Int32
	next.Store(uint32(affineAggregateDynamicStart(n, workers)))
	valid.Store(1)

	var infinity blstPublicKey
	var wg sync.WaitGroup
	for workerID := 0; workerID < workers; workerID++ {
		wg.Add(1)
		go func(workerID int) {
			defer wg.Done()
			var encoded [8][compressedP1Bytes]byte
			if !forAffineAggregateWorkerBatches(workerID, n, &next, &valid, func(start int, count int) bool {
				for i := 0; i < count; i++ {
					if len(pubs[misses[start+i]]) != compressedP1Bytes {
						return false
					}
					copy(encoded[i][:], pubs[misses[start+i]])
				}
				// Heap points: they outlive this call through out and pubkeyCache.
				batch := make([]blstPublicKey, count)
				base := unsafe.Pointer(&batch[0])
				if !avxbridge.P1UncompressBatch8(unsafe.Pointer(&encoded[0][0]), count, base) {
					return false
				}
				checked := false
				if activeBackend == backendOpt {
					checked = avxbridge.P1AffinesGroupcheckOpt(base, count)
				} else {
					checked = avxbridge.P1AffinesGroupcheckBatch8(base, count)
				}
				if !checked {
					return false
				}
				for i := 0; i < count; i++ {
					// KeyValidate semantics: the point at infinity is not a valid key
					// (the group checks above already reject it; keep it explicit).
					if batch[i].Equals(&infinity) {
						return false
					}
					out[misses[start+i]] = &batch[i]
				}
				return true
			}) {
				valid.Store(0)
			}
		}(workerID)
	}
	wg.Wait()
	if valid.Load() == 0 {
		return true, false
	}
	// Insert into pubkeyCache from this goroutine only: nonblocking.LRU.Add
	// updates an existing entry's value without holding a lock, so two workers
	// adding the same (repeated) key concurrently would race. Sequential
	// insertion after validation matches publicKeyFromBytes semantics.
	for _, idx := range misses {
		var key [compressedP1Bytes]byte
		copy(key[:], pubs[idx])
		pubkeyCache.Add(key, &PublicKey{p: out[idx]})
	}
	return true, true
}

func aggregateCompressedP1WithAVX(points [][]byte, groupcheck bool) (*blstPublicKey, bool) {
	if !useAVXBackend() || !avxbridge.Available() || len(points) == 0 {
		return nil, false
	}

	workers := chooseAffineAggregateWorkers(len(points))
	results := make(chan p1AccumResult, workers)
	var next atomic.Uint32
	var valid atomic.Int32
	next.Store(uint32(affineAggregateDynamicStart(len(points), workers)))
	valid.Store(1)

	for workerID := 0; workerID < workers; workerID++ {
		workerID := workerID
		go func() {
			acc := avxbridge.NewP1Accumulator()
			var batch [8]blstPublicKey
			var encoded [8][compressedP1Bytes]byte

			if acc == nil {
				valid.Store(0)
				results <- p1AccumResult{ok: false}
				return
			}

			nonEmpty := false
			ok := forAffineAggregateWorkerBatches(workerID, len(points), &next, &valid, func(start int, count int) bool {
				for i := 0; i < count; i++ {
					if len(points[start+i]) != compressedP1Bytes {
						return false
					}
					copy(encoded[i][:], points[start+i])
				}
				if !avxbridge.P1UncompressBatch8(unsafe.Pointer(&encoded[0][0]), count, unsafe.Pointer(&batch[0])) {
					return false
				}

				base := unsafe.Pointer(&batch[0])
				if groupcheck {
					// opt: subgroup check (continuous computation). avx
					// decompression and point-add accumulation stay.
					checked := false
					if activeBackend == backendOpt {
						checked = avxbridge.P1AffinesGroupcheckOpt(base, count)
					} else {
						checked = avxbridge.P1AffinesGroupcheckBatch8(base, count)
					}
					if !checked {
						return false
					}
				}
				if !acc.AddAffinesBatch8(base, count) {
					return false
				}
				nonEmpty = true
				return true
			})
			if !ok {
				valid.Store(0)
				acc.Free()
				results <- p1AccumResult{ok: false}
				return
			}
			results <- p1AccumResult{acc: acc, ok: true, nonEmpty: nonEmpty}
		}()
	}

	return mergeP1AccumulatorResults(results, workers)
}

func aggregateCompressedP2WithAVX(points [][]byte, groupcheck bool) (*blstSignature, bool) {
	if !useAVXBackend() || !avxbridge.Available() || len(points) == 0 {
		return nil, false
	}

	workers := chooseAffineAggregateWorkers(len(points))
	results := make(chan p2AccumResult, workers)
	var next atomic.Uint32
	var valid atomic.Int32
	next.Store(uint32(affineAggregateDynamicStart(len(points), workers)))
	valid.Store(1)

	for workerID := 0; workerID < workers; workerID++ {
		workerID := workerID
		go func() {
			acc := avxbridge.NewP2Accumulator()
			var batch [8]blstSignature
			var encoded [8][compressedP2Bytes]byte

			if acc == nil {
				valid.Store(0)
				results <- p2AccumResult{ok: false}
				return
			}

			nonEmpty := false
			ok := forAffineAggregateWorkerBatches(workerID, len(points), &next, &valid, func(start int, count int) bool {
				for i := 0; i < count; i++ {
					if len(points[start+i]) != compressedP2Bytes {
						return false
					}
					copy(encoded[i][:], points[start+i])
				}
				base := unsafe.Pointer(&batch[0])
				if activeBackend == backendOpt {
					// opt: decompression and subgroup check (continuous
					// computations); the avx point-add accumulation below stays.
					if !avxbridge.P2UncompressUpTo8Opt(unsafe.Pointer(&encoded[0][0]), count, base) {
						return false
					}
					if groupcheck && !avxbridge.P2AffinesGroupcheckOpt(base, count) {
						return false
					}
				} else {
					ok := avxbridge.P2UncompressBatch8(unsafe.Pointer(&encoded[0][0]), count, base)
					if useFastP2Uncompress() {
						ok = avxbridge.P2UncompressBatch8Fast(unsafe.Pointer(&encoded[0][0]), count, base)
					}
					if !ok {
						return false
					}
					if groupcheck && !avxbridge.P2AffinesGroupcheckBatch8(base, count) {
						return false
					}
				}
				if !acc.AddAffinesBatch8(base, count) {
					return false
				}
				nonEmpty = true
				return true
			})
			if !ok {
				valid.Store(0)
				acc.Free()
				results <- p2AccumResult{ok: false}
				return
			}
			results <- p2AccumResult{acc: acc, ok: true, nonEmpty: nonEmpty}
		}()
	}

	return mergeP2AccumulatorResults(results, workers)
}
