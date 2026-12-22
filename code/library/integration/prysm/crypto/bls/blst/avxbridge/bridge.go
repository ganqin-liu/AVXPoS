//go:build linux && amd64 && !blst_disabled

package avxbridge

/*
#cgo CFLAGS: -O3 -fomit-frame-pointer -m64 -mavx2 -mbmi2 -madx -mavx512f -mavx512dq -mavx512bw -mavx512vl -mavx512ifma -fwrapv -mtune=native -z noexecstack -w
#cgo CFLAGS: -I${SRCDIR}/../../../../../bindings -I${SRCDIR}/../../../../../src -I${SRCDIR}/../../../../../src_blst
#include "bridge.h"
*/
import "C"

import (
	crand "crypto/rand"
	"os"
	"runtime"
	"strconv"
	"sync"
	"sync/atomic"
	"unsafe"

	"github.com/klauspost/cpuid/v2"
)

// targetItemsPerWorker is the default amortization target for range-based
// pairing work. It prevents large Go worker counts from fragmenting the input
// into ranges that are too small to benefit from native SIMD kernels.
const targetItemsPerWorker = 32
const (
	p1CompressedBytes = 48
	p2CompressedBytes = 96
)

// requiredAVX512Features is both the runtime deployment contract and the
// explicit compiler target above. cpuid reports AVX-512 features only when the
// operating system has enabled the necessary XCR0 state, so this prevents a
// binary built on an AVX-512 host from entering native code on an incompatible
// host or virtual machine.
var requiredAVX512Features = [...]cpuid.FeatureID{
	cpuid.AVX,
	cpuid.AVX2,
	cpuid.BMI2,
	cpuid.ADX,
	cpuid.AVX512F,
	cpuid.AVX512DQ,
	cpuid.AVX512BW,
	cpuid.AVX512VL,
	cpuid.AVX512IFMA,
}

func supportsRequiredAVX512(has func(cpuid.FeatureID) bool) bool {
	for _, feature := range requiredAVX512Features {
		if !has(feature) {
			return false
		}
	}
	return true
}

// Available is checked by blst.useAVXBackend and all AVX-enabled call paths.
// It is deliberately a runtime gate, not a build-host assumption.
// Go callers:
//   - crypto/bls/blst/backend_avx_enabled.go:useAVXBackend
//   - crypto/bls/blst/aggregate_avx_enabled.go aggregate helpers
func Available() bool {
	return supportsRequiredAVX512(cpuid.CPU.Has)
}

// CgoNoop is used by package benchmarks to measure cgo call overhead.
func CgoNoop() bool {
	return C.avx_cgo_noop() != 0
}

type pairingCtx struct {
	opt bool
	ptr unsafe.Pointer
}

type P1Accumulator struct {
	ptr unsafe.Pointer
}

type P2Accumulator struct {
	ptr unsafe.Pointer
}

type BatchPlanRange struct {
	Start int
	End   int
}

// newPairingCtx is an internal wrapper around the C pairing context.
// Go callers:
//   - AggregateVerifyMinPkAffine
//   - MultipleAggregateVerifyMinPkAffine
func newPairingCtx(dst []byte) *pairingCtx {
	p := C.avx_pairing_new_ctx(ptrOrNil(dst), C.size_t(len(dst)))
	if p == nil {
		return nil
	}
	return &pairingCtx{ptr: p}
}

func (p *pairingCtx) free() {
	if p == nil || p.ptr == nil {
		return
	}
	C.avx_pairing_free_ctx(p.ptr)
	p.ptr = nil
}

func (p *pairingCtx) finalverify() bool {
	if p == nil || p.ptr == nil {
		return false
	}
	if p.opt {
		return p.finalverify4()
	}
	return C.avx_pairing_finalverify_ctx(p.ptr) != 0
}

// NewP1Accumulator creates an AVX accumulator for summing G1/P1 affine points.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go:
//     aggregateP1AffineValuesWithAVX, aggregateP1PointersWithAVX,
//     aggregateCompressedP1WithAVX, mergeP1AccumulatorResults
func NewP1Accumulator() *P1Accumulator {
	ptr := C.avx_p1_accum_new()
	if ptr == nil {
		return nil
	}
	return &P1Accumulator{ptr: ptr}
}

// Free releases a P1Accumulator created by NewP1Accumulator.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go P1 aggregation workers/merge
func (p *P1Accumulator) Free() {
	if p == nil || p.ptr == nil {
		return
	}
	C.avx_p1_accum_free(p.ptr)
	p.ptr = nil
}

// AddAffinesBatch8 adds up to 8 contiguous blstPublicKey/P1 affine values.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go:
//     aggregateP1AffineValuesWithAVX, aggregateP1PointersWithAVX,
//     aggregateCompressedP1WithAVX
func (p *P1Accumulator) AddAffinesBatch8(points unsafe.Pointer, n int) bool {
	if p == nil || p.ptr == nil || points == nil || n <= 0 || n > 8 {
		return false
	}
	return C.avx_p1_accum_add_affine_batch8(p.ptr, (*C.blst_p1_affine)(points), C.size_t(n)) != 0
}

// Merge combines two P1 accumulators without converting to affine.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go:mergeP1AccumulatorsTree
func (p *P1Accumulator) Merge(other *P1Accumulator) bool {
	if p == nil || p.ptr == nil || other == nil || other.ptr == nil {
		return false
	}
	return C.avx_p1_accum_merge(p.ptr, other.ptr) != 0
}

// ToAffine materializes the final P1 accumulator into one blstPublicKey.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go:mergeP1AccumulatorResults
func (p *P1Accumulator) ToAffine(out unsafe.Pointer) bool {
	if p == nil || p.ptr == nil || out == nil {
		return false
	}
	return C.avx_p1_accum_to_affine(p.ptr, (*C.blst_p1_affine)(out)) != 0
}

// NewP2Accumulator creates an AVX accumulator for summing G2/P2 affine points.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go:
//     aggregateP2AffineValuesWithAVX, aggregateP2PointersWithAVX,
//     aggregateCompressedP2WithAVX, mergeP2AccumulatorResults
func NewP2Accumulator() *P2Accumulator {
	ptr := C.avx_p2_accum_new()
	if ptr == nil {
		return nil
	}
	return &P2Accumulator{ptr: ptr}
}

// Free releases a P2Accumulator created by NewP2Accumulator.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go P2 aggregation workers/merge
func (p *P2Accumulator) Free() {
	if p == nil || p.ptr == nil {
		return
	}
	C.avx_p2_accum_free(p.ptr)
	p.ptr = nil
}

// AddAffinesBatch8 adds up to 8 contiguous blstSignature/P2 affine values.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go:
//     aggregateP2AffineValuesWithAVX, aggregateP2PointersWithAVX,
//     aggregateCompressedP2WithAVX
func (p *P2Accumulator) AddAffinesBatch8(points unsafe.Pointer, n int) bool {
	if p == nil || p.ptr == nil || points == nil || n <= 0 || n > 8 {
		return false
	}
	return C.avx_p2_accum_add_affine_batch8(p.ptr, (*C.blst_p2_affine)(points), C.size_t(n)) != 0
}

// Merge combines two P2 accumulators without converting to affine.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go:mergeP2AccumulatorsTree
func (p *P2Accumulator) Merge(other *P2Accumulator) bool {
	if p == nil || p.ptr == nil || other == nil || other.ptr == nil {
		return false
	}
	return C.avx_p2_accum_merge(p.ptr, other.ptr) != 0
}

// ToAffine materializes the final P2 accumulator into one blstSignature.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go:mergeP2AccumulatorResults
func (p *P2Accumulator) ToAffine(out unsafe.Pointer) bool {
	if p == nil || p.ptr == nil || out == nil {
		return false
	}
	return C.avx_p2_accum_to_affine(p.ptr, (*C.blst_p2_affine)(out)) != 0
}

func p1AffineAt(base unsafe.Pointer, idx int) *C.blst_p1_affine {
	return (*C.blst_p1_affine)(unsafe.Add(base, idx*int(C.sizeof_blst_p1_affine)))
}

func p2AffineAt(base unsafe.Pointer, idx int) *C.blst_p2_affine {
	return (*C.blst_p2_affine)(unsafe.Add(base, idx*int(C.sizeof_blst_p2_affine)))
}

// P1UncompressBatch8 uncompresses up to 8 compressed pubkeys into P1 affine.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go:aggregateCompressedP1WithAVX
func P1UncompressBatch8(encoded unsafe.Pointer, n int, out unsafe.Pointer) bool {
	if encoded == nil || out == nil || n <= 0 || n > 8 {
		return false
	}
	return C.avx_p1s_uncompress_batch8(
		(*C.uint8_t)(encoded),
		C.size_t(n),
		(*C.blst_p1_affine)(out),
	) != 0
}

// P2UncompressBatch8 uncompresses up to 8 compressed signatures into P2 affine.
// Go callers:
//   - crypto/bls/blst/signature_avx_enabled.go:batchUncompressP2IntoAffineBuf
//   - crypto/bls/blst/aggregate_avx_enabled.go:aggregateCompressedP2WithAVX
func P2UncompressBatch8(encoded unsafe.Pointer, n int, out unsafe.Pointer) bool {
	if encoded == nil || out == nil || n <= 0 || n > 8 {
		return false
	}
	return C.avx_p2s_uncompress_batch8(
		(*C.uint8_t)(encoded),
		C.size_t(n),
		(*C.blst_p2_affine)(out),
	) != 0
}

// P2UncompressBatch8Fast uses the alternate P2 batch-uncompress path.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go:aggregateCompressedP2WithAVX
//     when PRYSM_AVX_P2_UNCOMPRESS_FAST=1
func P2UncompressBatch8Fast(encoded unsafe.Pointer, n int, out unsafe.Pointer) bool {
	if encoded == nil || out == nil || n <= 0 || n > 8 {
		return false
	}
	return C.avx_p2s_uncompress_batch8_fast(
		(*C.uint8_t)(encoded),
		C.size_t(n),
		(*C.blst_p2_affine)(out),
	) != 0
}

// P1AffinesGroupcheckBatch8 checks subgroup membership for up to 8 P1 affines.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go P1 aggregate helpers when
//     groupcheck=true
func P1AffinesGroupcheckBatch8(points unsafe.Pointer, n int) bool {
	if points == nil || n <= 0 || n > 8 {
		return false
	}
	return C.avx_p1_affines_groupcheck_batch8(
		(*C.blst_p1_affine)(points),
		C.size_t(n),
	) != 0
}

// P2AffinesGroupcheckBatch8 checks subgroup membership for up to 8 P2 affines.
// Go callers:
//   - crypto/bls/blst/aggregate_avx_enabled.go P2 aggregate helpers when
//     groupcheck=true
func P2AffinesGroupcheckBatch8(points unsafe.Pointer, n int) bool {
	if points == nil || n <= 0 || n > 8 {
		return false
	}
	return C.avx_p2_affines_groupcheck_batch8(
		(*C.blst_p2_affine)(points),
		C.size_t(n),
	) != 0
}

// chooseBatchWorkers chooses worker count for range-based pairing work.
// Go callers:
//   - AggregateVerifyMinPkAffine
//   - MultipleAggregateVerifyMinPkAffine
//   - BatchPlanForTesting
func chooseBatchWorkers(n int) int {
	fullBlocks := n / 8
	if fullBlocks == 0 {
		return 1
	}

	if s := os.Getenv("PRYSM_AVX_BATCH_WORKERS"); s != "" {
		if v, err := strconv.Atoi(s); err == nil {
			if v < 1 {
				return 1
			}
			if v > fullBlocks {
				return fullBlocks
			}
			return v
		}
	}

	workers := runtime.GOMAXPROCS(0)
	if workers > fullBlocks {
		workers = fullBlocks
	}

	targetBlocks := targetItemsPerWorker / 8
	if targetBlocks < 1 {
		targetBlocks = 1
	}
	if fullBlocks >= targetBlocks {
		maxWorkers := fullBlocks / targetBlocks
		if maxWorkers < 1 {
			maxWorkers = 1
		}
		if workers > maxWorkers {
			workers = maxWorkers
		}
	}

	if workers < 1 {
		workers = 1
	}
	return workers
}

// chooseMAVBatchWorkers starts from GOMAXPROCS, then lets splitMAVBatchRanges
// round each worker range to sizes supported efficiently by the native
// MultipleAggregateVerify selector. This differs from AggregateVerify, where
// the splitter preserves 8-aligned ranges and assigns only the final tail.
// batchAwareMAVWorkers keeps at least two items in every worker range.
//
// The default policy below gives every range a single item whenever n is at most
// the thread budget, since it takes min(GOMAXPROCS, n) workers. The native path
// then runs width one. In the start-up sweep of this library (results/calibration/
// in the artifact), the default was within 1.9% of the fastest partition for
// n = 2, 3, 4 on a four-thread host. On a 32-thread host it was up to 17.2%
// slower (14.7% at n = 32), as ranges of two items often outperformed ranges of
// one, and it was the fastest partition at n = 8.
//
// batchAwareMAVWorkers is a fixed rule rather than a tuned policy: a production
// rule needs a per-platform sweep of batch size against worker count, so it is
// opt-in via PRYSM_AVX_BATCH_WORKERS=auto and the default is unchanged.
func batchAwareMAVWorkers(n int) int {
	workers := runtime.GOMAXPROCS(0)
	if workers > n {
		workers = n
	}
	if workers < 1 {
		return 1
	}
	if n < 2*workers {
		workers = (n + 1) / 2
	}
	if workers < 1 {
		workers = 1
	}
	return workers
}

func chooseMAVBatchWorkers(n int) int {
	if n <= 0 {
		return 1
	}

	if s := os.Getenv(BatchWorkersEnv); s != "" {
		if s == "auto" {
			return batchAwareMAVWorkers(n)
		}
		if s == BatchWorkersCalibrate {
			if w := calibratedMAVWorkers(n); w > 0 {
				return w
			}
			return DefaultMAVWorkers(n)
		}
		if v, err := strconv.Atoi(s); err == nil {
			if v < 1 {
				return 1
			}
			if v > n {
				return n
			}
			return v
		}
	}

	return DefaultMAVWorkers(n)
}

// BatchWorkersEnv selects the VerifyMultipleSignatures worker policy: unset uses
// Prysm's min(GOMAXPROCS, n); an integer fixes the worker count; "auto" keeps at
// least two items per range; "calibrate" uses the table installed by the
// start-up calibration (crypto/bls/blst/worker_calibration*.go) and the default
// for sizes it does not cover or before it has finished.
const (
	BatchWorkersEnv       = "PRYSM_AVX_BATCH_WORKERS"
	BatchWorkersCalibrate = "calibrate"
)

// DefaultMAVWorkers is Prysm's default plan, min(GOMAXPROCS, n) workers.
func DefaultMAVWorkers(n int) int {
	workers := runtime.GOMAXPROCS(0)
	if workers > n {
		workers = n
	}
	if workers < 1 {
		workers = 1
	}
	return workers
}

// mavWorkerTable maps batch size to the calibrated worker count; 0 (or a size
// beyond the table) means the default plan. It is replaced atomically, so
// concurrent verifications see either the old or the new table.
var mavWorkerTable atomic.Pointer[[]int]

// SetMAVWorkerTable installs a calibrated table (nil removes it). The table is
// copied; entry n is the worker count for batches of n items, 0 = default.
func SetMAVWorkerTable(table []int) {
	if table == nil {
		mavWorkerTable.Store(nil)
		return
	}
	t := append([]int(nil), table...)
	mavWorkerTable.Store(&t)
}

// MAVWorkerTable returns a copy of the installed table, or nil.
func MAVWorkerTable() []int {
	p := mavWorkerTable.Load()
	if p == nil {
		return nil
	}
	return append([]int(nil), (*p)...)
}

func calibratedMAVWorkers(n int) int {
	p := mavWorkerTable.Load()
	if p == nil || n <= 0 || n >= len(*p) {
		return 0
	}
	w := (*p)[n]
	if w > n {
		w = n
	}
	return w
}

// MAVPlanSizes returns the native range sizes that a VerifyMultipleSignatures
// call of n items executes with the given worker count; a single entry with
// workers < 2 is the single-context path without a merge.
func MAVPlanSizes(n, workers int) (sizes []int, merged bool) {
	if n <= 0 {
		return nil, false
	}
	if workers > n {
		workers = n
	}
	if workers < 2 {
		return []int{n}, false
	}
	for _, r := range splitMAVBatchRanges(n, workers) {
		sizes = append(sizes, r.End-r.Start)
	}
	return sizes, true
}

// splitBatchRange splits work into 8-aligned ranges, putting the tail on the
// last worker.
// Go callers:
//   - AggregateVerifyMinPkAffine
//   - BatchPlanForTesting
func splitBatchRange(n, workers, wid int) (int, int) {
	fullBlocks := n / 8
	tail := n % 8

	startBlock := (wid * fullBlocks) / workers
	endBlock := ((wid + 1) * fullBlocks) / workers
	start := startBlock * 8
	end := endBlock * 8
	if wid == workers-1 {
		end += tail
	}
	return start, end
}

// mavWorkerItemsCeil rounds a tentative per-worker item count to one of the
// measured native fast-path sizes. The 12/16/24 cases are kept because fixed
// 8-lane partitioning can over-schedule small multi-threaded Prysm batches.
func mavWorkerItemsCeil(target int) int {
	if target < 1 {
		target = 1
	}
	switch {
	case target <= 1:
		return 1
	case target <= 2:
		return 2
	case target <= 4:
		return 4
	case target <= 8:
		return 8
	case target <= 12:
		return 12
	case target <= 16:
		return 16
	case target <= 24:
		return 24
	default:
		return ((target + 7) / 8) * 8
	}
}

// splitMAVBatchRanges splits MultipleAggregateVerify work into contiguous
// ranges whose non-tail sizes land on the measured fast path sizes:
// 1, 2, 4, 8, 12, 16, then 24 and every +8 after that. This is the Go-side
// scheduling policy used to avoid padding every worker up to a full 8-lane
// batch when the caller supplies only a SIMD-unfriendly number of tasks.
func splitMAVBatchRanges(n, maxWorkers int) []BatchPlanRange {
	if n <= 0 {
		return nil
	}
	if maxWorkers < 1 {
		maxWorkers = 1
	}
	if maxWorkers > n {
		maxWorkers = n
	}

	target := (n + maxWorkers - 1) / maxWorkers
	size := mavWorkerItemsCeil(target)
	ranges := make([]BatchPlanRange, 0, (n+size-1)/size)
	for start := 0; start < n; start += size {
		end := start + size
		if end > n {
			end = n
		}
		ranges = append(ranges, BatchPlanRange{Start: start, End: end})
	}
	return ranges
}

// BatchPlanForTesting exposes the worker split plan for benchmark tests.
// Go callers:
//   - crypto/bls/blst/bls_benchmark_avx_plan_test.go
func BatchPlanForTesting(n int) (int, []BatchPlanRange) {
	workers := chooseBatchWorkers(n)
	ranges := make([]BatchPlanRange, 0, workers)
	for wid := range workers {
		start, end := splitBatchRange(n, workers, wid)
		ranges = append(ranges, BatchPlanRange{Start: start, End: end})
	}
	return workers, ranges
}

// MAVBatchPlanForTesting exposes the MultipleAggregateVerify worker split plan.
// Go callers:
//   - crypto/bls/blst/bls_benchmark_avx_plan_test.go
func MAVBatchPlanForTesting(n int) (int, []BatchPlanRange) {
	workers := chooseMAVBatchWorkers(n)
	ranges := splitMAVBatchRanges(n, workers)
	return len(ranges), ranges
}

// aggregateRangeIntoCtx streams a contiguous AggregateVerify range into one
// pairing ctx. The C side dispatches 8/4/2/1 kernels by range size.
// Go callers:
//   - AggregateVerifyMinPkAffine
func aggregateRangeIntoCtx(ctx *pairingCtx, pksAffine unsafe.Pointer, msgs [][32]byte, start, end int, sig *C.blst_p2_affine) bool {
	if ctx == nil || ctx.ptr == nil || pksAffine == nil || start < 0 || end > len(msgs) || start >= end {
		return false
	}
	if ctx.opt {
		return aggregateRangeIntoCtx4(ctx, pksAffine, msgs, start, end, sig)
	}
	return C.avx_pairing_chk_n_aggr_pk_in_g1_range_ctx(
		ctx.ptr,
		p1AffineAt(pksAffine, start),
		sig,
		(*C.uint8_t)(unsafe.Pointer(&msgs[start][0])),
		C.size_t(end-start),
	) != 0
}

// multipleRangeIntoCtx streams a contiguous MultipleAggregateVerify range into
// one pairing ctx, with one 64-bit random scalar per item.
// Go callers:
//   - MultipleAggregateVerifyMinPkAffine
func multipleRangeIntoCtx(ctx *pairingCtx, sigsAffine unsafe.Pointer, pksAffine unsafe.Pointer, msgs [][32]byte, scalars64 []byte, start, end int) bool {
	if ctx == nil || ctx.ptr == nil || sigsAffine == nil || pksAffine == nil || start < 0 || end > len(msgs) || start >= end {
		return false
	}
	if len(scalars64) != len(msgs)*8 {
		return false
	}
	return C.avx_pairing_chk_n_mul_n_aggr_pk_in_g1_range_ctx(
		ctx.ptr,
		p1AffineAt(pksAffine, start),
		p2AffineAt(sigsAffine, start),
		(*C.uint8_t)(unsafe.Pointer(&msgs[start][0])),
		(*C.uint8_t)(unsafe.Pointer(&scalars64[start*8])),
		C.size_t(end-start),
	) != 0
}

// compressedMultipleRangeIntoCtx streams a contiguous MultipleAggregateVerify
// range with compressed P2 signatures. The C side handles signature
// uncompress, subgroup test, scalar mul, hash-to-curve, and Miller loop.
// Go callers:
//   - MultipleAggregateVerifyMinPkCompressedSigs
func compressedMultipleRangeIntoCtx(ctx *pairingCtx, sigs96 []byte, pksAffine unsafe.Pointer, msgs [][32]byte, scalars64 []byte, start, end int) bool {
	if ctx == nil || ctx.ptr == nil || pksAffine == nil || start < 0 || end > len(msgs) || start >= end {
		return false
	}
	if len(sigs96) != len(msgs)*p2CompressedBytes || len(scalars64) != len(msgs)*8 {
		return false
	}
	if ctx.opt {
		return compressedMultipleRangeIntoCtx4(ctx, sigs96, pksAffine, msgs, scalars64, start, end)
	}
	return C.avx_pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_range_ctx(
		ctx.ptr,
		p1AffineAt(pksAffine, start),
		(*C.uint8_t)(unsafe.Pointer(&sigs96[start*p2CompressedBytes])),
		(*C.uint8_t)(unsafe.Pointer(&msgs[start][0])),
		(*C.uint8_t)(unsafe.Pointer(&scalars64[start*8])),
		C.size_t(end-start),
	) != 0
}

// mergeCommittedPairingCtxsTree merges worker pairing contexts pairwise to
// avoid a long serial merge tail on the main goroutine.
// Go callers:
//   - AggregateVerifyMinPkAffine
//   - MultipleAggregateVerifyMinPkAffine
func mergeCommittedPairingCtxsTree(ctxs []*pairingCtx) (*pairingCtx, bool) {
	if len(ctxs) == 0 {
		return nil, true
	}

	for len(ctxs) > 1 {
		pairs := len(ctxs) / 2
		if pairs != 0 {
			var valid atomic.Int32
			var wg sync.WaitGroup

			valid.Store(1)
			wg.Add(pairs)
			for i := 0; i < pairs; i++ {
				left := ctxs[i*2]
				right := ctxs[i*2+1]
				go func() {
					defer wg.Done()
					if valid.Load() == 0 {
						return
					}
					if left == nil || left.ptr == nil || right == nil || right.ptr == nil {
						valid.Store(0)
						return
					}
					if C.avx_pairing_merge_committed_ctx(left.ptr, right.ptr) == 0 {
						valid.Store(0)
					}
				}()
			}
			wg.Wait()
			if valid.Load() == 0 {
				for _, ctx := range ctxs {
					if ctx != nil {
						ctx.free()
					}
				}
				return nil, false
			}
			for i := 0; i < pairs; i++ {
				ctxs[i*2+1].free()
			}
		}

		next := ctxs[:0]
		for i := 0; i+1 < len(ctxs); i += 2 {
			next = append(next, ctxs[i])
		}
		if len(ctxs)&1 != 0 {
			next = append(next, ctxs[len(ctxs)-1])
		}
		ctxs = next
	}

	return ctxs[0], true
}

// VerifyMinPkAffine verifies an already-decompressed min-pubkey signature.
// Go callers:
//   - crypto/bls/blst/signature_avx_enabled.go:verifyWithAVXMinPk
//   - crypto/bls/blst/signature_avx_enabled.go:fastAggregateVerifyWithAVXMinPk
func VerifyMinPkAffine(sigAffine unsafe.Pointer, pkAffine unsafe.Pointer, msg []byte, dst []byte) bool {
	if sigAffine == nil || pkAffine == nil {
		return false
	}
	msgPtr := ptrOrNil(msg)
	return C.avx_verify_pk_in_g1_affine(
		(*C.blst_p1_affine)(pkAffine),
		(*C.blst_p2_affine)(sigAffine),
		msgPtr, C.size_t(len(msg)),
		ptrOrNil(dst), C.size_t(len(dst)),
	) != 0
}

// AggregateVerifyMinPkAffine verifies an aggregate signature against contiguous
// decompressed P1 pubkeys and fixed 32-byte messages.
// Main Prysm path:
//   - crypto/bls/blst/signature.go:Signature.AggregateVerify
//   - crypto/bls/blst/signature_avx_enabled.go:aggregateVerifyWithAVXMinPk
func AggregateVerifyMinPkAffine(sigAffine unsafe.Pointer, pksAffine unsafe.Pointer, msgs [][32]byte, dst []byte) bool {
	return aggregateVerifyMinPkAffine(sigAffine, pksAffine, msgs, dst, false)
}

func aggregateVerifyMinPkAffine(sigAffine unsafe.Pointer, pksAffine unsafe.Pointer, msgs [][32]byte, dst []byte, opt bool) bool {
	n := len(msgs)
	if sigAffine == nil || pksAffine == nil || n == 0 {
		return false
	}

	workers := chooseBatchWorkers(n)
	if workers < 2 || n < 64 {
		ctx := newPairingCtxBackend(dst, opt)
		if ctx == nil {
			return false
		}
		defer ctx.free()
		if !aggregateRangeIntoCtx(ctx, pksAffine, msgs, 0, n, (*C.blst_p2_affine)(sigAffine)) {
			return false
		}
		return ctx.finalverify()
	}

	mainCtx := newPairingCtxBackend(dst, opt)
	if mainCtx == nil {
		return false
	}
	defer mainCtx.free()
	if C.avx_pairing_set_sig_in_g1_ctx(mainCtx.ptr, (*C.blst_p2_affine)(sigAffine)) == 0 {
		return false
	}
	if !mainCtx.commit() {
		return false
	}

	type result struct {
		ctx *pairingCtx
		ok  bool
	}
	results := make(chan result, workers)

	for wid := range workers {
		start, end := splitBatchRange(n, workers, wid)

		go func(start, end int) {
			ctx := newPairingCtxBackend(dst, opt)
			if ctx == nil {
				results <- result{ok: false}
				return
			}
			if !aggregateRangeIntoCtx(ctx, pksAffine, msgs, start, end, nil) {
				ctx.free()
				results <- result{ok: false}
				return
			}
			if !ctx.commit() {
				ctx.free()
				results <- result{ok: false}
				return
			}
			results <- result{ctx: ctx, ok: true}
		}(start, end)
	}

	ctxs := make([]*pairingCtx, 0, workers)
	ok := true
	for range workers {
		res := <-results
		if !res.ok || res.ctx == nil {
			ok = false
			continue
		}
		ctxs = append(ctxs, res.ctx)
	}
	if !ok {
		for _, ctx := range ctxs {
			ctx.free()
		}
		return false
	}
	if len(ctxs) != 0 {
		merged, ok := mergeCommittedPairingCtxsTree(ctxs)
		if !ok || merged == nil {
			return false
		}
		if C.avx_pairing_merge_committed_ctx(mainCtx.ptr, merged.ptr) == 0 {
			merged.free()
			return false
		}
		merged.free()
	}

	return mainCtx.finalverify()
}

// FastAggregateVerifyMinPkAffine aggregates contiguous decompressed P1 pubkeys
// then verifies one signature/message pair.
// Main Prysm path:
//   - crypto/bls/blst/signature.go:Signature.FastAggregateVerify
//   - crypto/bls/blst/signature.go:Signature.Eth2FastAggregateVerify
//   - crypto/bls/blst/signature_avx_enabled.go:fastAggregateVerifyWithAVXMinPk
func FastAggregateVerifyMinPkAffine(sigAffine unsafe.Pointer, pksAffine unsafe.Pointer, n int, msg []byte, dst []byte) bool {
	if sigAffine == nil || pksAffine == nil || n == 0 {
		return false
	}
	var aggPK C.blst_p1_affine
	if C.avx_p1s_add_affine(
		(*C.blst_p1_affine)(pksAffine),
		C.size_t(n),
		&aggPK,
	) == 0 {
		return false
	}
	return C.avx_verify_pk_in_g1_affine(
		&aggPK,
		(*C.blst_p2_affine)(sigAffine),
		ptrOrNil(msg), C.size_t(len(msg)),
		ptrOrNil(dst), C.size_t(len(dst)),
	) != 0
}

// MultipleAggregateVerifyMinPkAffine verifies many signature/pubkey/message
// triples using contiguous decompressed P2 signatures, P1 pubkeys, and 64-bit
// random scalars.
// Main Prysm path:
//   - crypto/bls/blst/signature.go:VerifyMultipleSignatures
//   - crypto/bls/blst/signature_avx_enabled.go:multipleVerifyWithAVXMinPk
func MultipleAggregateVerifyMinPkAffine(sigsAffine unsafe.Pointer, pksAffine unsafe.Pointer, msgs [][32]byte, scalars64 []byte, dst []byte) bool {
	n := len(msgs)
	if sigsAffine == nil || pksAffine == nil || n == 0 {
		return false
	}
	if len(scalars64) != n*8 {
		return false
	}
	workers := chooseMAVBatchWorkers(n)
	if workers < 2 {
		ctx := newPairingCtx(dst)
		if ctx == nil {
			return false
		}
		defer ctx.free()
		if !multipleRangeIntoCtx(ctx, sigsAffine, pksAffine, msgs, scalars64, 0, n) {
			return false
		}
		return ctx.finalverify()
	}

	mainCtx := newPairingCtx(dst)
	if mainCtx == nil {
		return false
	}
	defer mainCtx.free()
	if C.avx_pairing_commit_ctx(mainCtx.ptr) == 0 {
		return false
	}

	type result struct {
		ctx *pairingCtx
		ok  bool
	}
	ranges := splitMAVBatchRanges(n, workers)
	workers = len(ranges)
	results := make(chan result, workers)

	for _, r := range ranges {
		start, end := r.Start, r.End

		go func(start, end int) {
			ctx := newPairingCtx(dst)
			if ctx == nil {
				results <- result{ok: false}
				return
			}
			if !multipleRangeIntoCtx(ctx, sigsAffine, pksAffine, msgs, scalars64, start, end) {
				ctx.free()
				results <- result{ok: false}
				return
			}
			if C.avx_pairing_commit_ctx(ctx.ptr) == 0 {
				ctx.free()
				results <- result{ok: false}
				return
			}
			results <- result{ctx: ctx, ok: true}
		}(start, end)
	}

	ctxs := make([]*pairingCtx, 0, workers)
	ok := true
	for range workers {
		res := <-results
		if !res.ok || res.ctx == nil {
			ok = false
			continue
		}
		ctxs = append(ctxs, res.ctx)
	}
	if !ok {
		for _, ctx := range ctxs {
			ctx.free()
		}
		return false
	}
	if len(ctxs) != 0 {
		merged, ok := mergeCommittedPairingCtxsTree(ctxs)
		if !ok || merged == nil {
			return false
		}
		if C.avx_pairing_merge_committed_ctx(mainCtx.ptr, merged.ptr) == 0 {
			merged.free()
			return false
		}
		merged.free()
	}

	return mainCtx.finalverify()
}

// MultipleAggregateVerifyMinPkCompressedSigs verifies many
// signature/pubkey/message triples using compressed P2 signatures, contiguous
// decompressed P1 pubkeys, and 64-bit random scalars. This is the integrated
// Prysm MAV path: compressed signatures cross the bridge once, and each native
// range performs uncompression, subgroup checks, hash-to-curve, scalar
// multiplication, and Miller-loop accumulation before contexts are merged.
// Main Prysm path:
//   - crypto/bls/blst/signature.go:VerifyMultipleSignatures
//   - crypto/bls/blst/signature_avx_enabled.go:multipleVerifyWithAVXMinPk
func MultipleAggregateVerifyMinPkCompressedSigs(sigs96 []byte, pksAffine unsafe.Pointer, msgs [][32]byte, scalars64 []byte, dst []byte) bool {
	return multipleAggregateVerifyMinPkCompressedSigs(sigs96, pksAffine, msgs, scalars64, dst, false)
}

func multipleAggregateVerifyMinPkCompressedSigs(sigs96 []byte, pksAffine unsafe.Pointer, msgs [][32]byte, scalars64 []byte, dst []byte, opt bool) bool {
	return MultipleAggregateVerifyMinPkCompressedSigsWorkers(sigs96, pksAffine, msgs, scalars64, dst, opt, 0)
}

// MultipleAggregateVerifyMinPkCompressedSigsWorkers is the compressed-signature
// VMS path with an explicit worker count (workers <= 0 applies the configured
// policy). opt selects the AVXPoS 4 kernels. Used by the worker calibration.
func MultipleAggregateVerifyMinPkCompressedSigsWorkers(sigs96 []byte, pksAffine unsafe.Pointer, msgs [][32]byte, scalars64 []byte, dst []byte, opt bool, workers int) bool {
	n := len(msgs)
	if pksAffine == nil || n == 0 {
		return false
	}
	if len(sigs96) != n*p2CompressedBytes || len(scalars64) != n*8 {
		return false
	}
	if workers <= 0 {
		workers = chooseMAVBatchWorkers(n)
	}
	if workers > n {
		workers = n
	}
	if workers < 2 {
		ctx := newPairingCtxBackend(dst, opt)
		if ctx == nil {
			return false
		}
		defer ctx.free()
		if !compressedMultipleRangeIntoCtx(ctx, sigs96, pksAffine, msgs, scalars64, 0, n) {
			return false
		}
		return ctx.finalverify()
	}

	mainCtx := newPairingCtxBackend(dst, opt)
	if mainCtx == nil {
		return false
	}
	defer mainCtx.free()
	if !mainCtx.commit() {
		return false
	}

	type result struct {
		ctx *pairingCtx
		ok  bool
	}
	ranges := splitMAVBatchRanges(n, workers)
	workers = len(ranges)
	results := make(chan result, workers)

	for _, r := range ranges {
		start, end := r.Start, r.End

		go func(start, end int) {
			ctx := newPairingCtxBackend(dst, opt)
			if ctx == nil {
				results <- result{ok: false}
				return
			}
			if !compressedMultipleRangeIntoCtx(ctx, sigs96, pksAffine, msgs, scalars64, start, end) {
				ctx.free()
				results <- result{ok: false}
				return
			}
			if !ctx.commit() {
				ctx.free()
				results <- result{ok: false}
				return
			}
			results <- result{ctx: ctx, ok: true}
		}(start, end)
	}

	ctxs := make([]*pairingCtx, 0, workers)
	ok := true
	for range workers {
		res := <-results
		if !res.ok || res.ctx == nil {
			ok = false
			continue
		}
		ctxs = append(ctxs, res.ctx)
	}
	if !ok {
		for _, ctx := range ctxs {
			ctx.free()
		}
		return false
	}
	if len(ctxs) != 0 {
		merged, ok := mergeCommittedPairingCtxsTree(ctxs)
		if !ok || merged == nil {
			return false
		}
		if C.avx_pairing_merge_committed_ctx(mainCtx.ptr, merged.ptr) == 0 {
			merged.free()
			return false
		}
		merged.free()
	}

	return mainCtx.finalverify()
}

// VerifyMinPk verifies compressed min-pubkey inputs directly.
// Go callers:
//   - currently not used by the main Prysm path; VerifyMinPkAffine is used
//     after Go-side decompression/caching.
func VerifyMinPk(sigCompressed []byte, pkCompressed []byte, msg []byte, dst []byte) bool {
	if len(sigCompressed) != 96 || len(pkCompressed) != 48 {
		return false
	}
	msgPtr := ptrOrNil(msg)
	return C.avx_verify_pk_in_g1(
		(*C.uint8_t)(unsafe.Pointer(&pkCompressed[0])), C.size_t(len(pkCompressed)),
		(*C.uint8_t)(unsafe.Pointer(&sigCompressed[0])), C.size_t(len(sigCompressed)),
		msgPtr, C.size_t(len(msg)),
		ptrOrNil(dst), C.size_t(len(dst)),
	) != 0
}

// AggregateVerifyMinPk verifies compressed aggregate-verify inputs directly.
// Go callers:
//   - currently not used by the main Prysm path; kept as a compressed-input
//     bridge and older experiment path.
func AggregateVerifyMinPk(sigCompressed []byte, pkCompressed [][]byte, msgs [][]byte, dst []byte) bool {
	n := len(pkCompressed)
	if len(sigCompressed) != 96 || n == 0 || len(msgs) != n {
		return false
	}
	for i := 0; i < n; i++ {
		if len(pkCompressed[i]) != 48 {
			return false
		}
	}

	pkPtrs, pkLens, freePK := makeCByteArrays(pkCompressed)
	if freePK == nil {
		return false
	}
	defer freePK()

	msgPtrs, msgLens, freeMsgs := makeCByteArrays(msgs)
	if freeMsgs == nil {
		return false
	}
	defer freeMsgs()

	return C.avx_aggregate_verify_pk_in_g1(
		(*C.uint8_t)(unsafe.Pointer(&sigCompressed[0])), C.size_t(len(sigCompressed)),
		pkPtrs, pkLens,
		msgPtrs, msgLens,
		C.size_t(n),
		ptrOrNil(dst), C.size_t(len(dst)),
	) != 0
}

// FastAggregateVerifyMinPk verifies compressed fast-aggregate-verify inputs.
// Go callers:
//   - currently not used by the main Prysm path; FastAggregateVerifyMinPkAffine
//     is used after Go-side decompression/caching.
func FastAggregateVerifyMinPk(sigCompressed []byte, pkCompressed [][]byte, msg []byte, dst []byte) bool {
	n := len(pkCompressed)
	if len(sigCompressed) != 96 || n == 0 {
		return false
	}
	for i := 0; i < n; i++ {
		if len(pkCompressed[i]) != 48 {
			return false
		}
	}

	pkPtrs, pkLens, freePK := makeCByteArrays(pkCompressed)
	if freePK == nil {
		return false
	}
	defer freePK()

	msgPtr := ptrOrNil(msg)
	return C.avx_fast_aggregate_verify_pk_in_g1(
		(*C.uint8_t)(unsafe.Pointer(&sigCompressed[0])), C.size_t(len(sigCompressed)),
		pkPtrs, pkLens,
		C.size_t(n),
		msgPtr, C.size_t(len(msg)),
		ptrOrNil(dst), C.size_t(len(dst)),
	) != 0
}

// MultipleAggregateVerifyMinPk verifies compressed multiple-aggregate-verify
// inputs directly and generates 64-bit random scalars internally.
// Go callers:
//   - currently not used by the main Prysm path; MultipleAggregateVerifyMinPkAffine
//     is used after Go-side batch decompression.
func MultipleAggregateVerifyMinPk(sigCompressed [][]byte, pkCompressed [][]byte, msgs [][]byte, dst []byte) bool {
	n := len(sigCompressed)
	if n == 0 || len(pkCompressed) != n || len(msgs) != n {
		return false
	}
	for i := 0; i < n; i++ {
		if len(sigCompressed[i]) != 96 || len(pkCompressed[i]) != 48 {
			return false
		}
	}

	sigPtrs, sigLens, freeSigs := makeCByteArrays(sigCompressed)
	if freeSigs == nil {
		return false
	}
	defer freeSigs()

	pkPtrs, pkLens, freePK := makeCByteArrays(pkCompressed)
	if freePK == nil {
		return false
	}
	defer freePK()

	msgPtrs, msgLens, freeMsgs := makeCByteArrays(msgs)
	if freeMsgs == nil {
		return false
	}
	defer freeMsgs()

	scalars := make([][]byte, n)
	scalarBits := make([]uint64, n)
	for i := 0; i < n; i++ {
		scalars[i] = make([]byte, 8)
		_, err := crand.Read(scalars[i])
		if err != nil {
			return false
		}
		allZero := true
		for _, b := range scalars[i] {
			if b != 0 {
				allZero = false
				break
			}
		}
		if allZero {
			scalars[i][0] = 1
		}
		scalarBits[i] = 64
	}

	scalarPtrs, _, freeScalars := makeCByteArrays(scalars)
	if freeScalars == nil {
		return false
	}
	defer freeScalars()

	scalarBitsPtr, freeBits := makeCSizeArray(scalarBits)
	if freeBits == nil {
		return false
	}
	defer freeBits()

	return C.avx_multiple_aggregate_verify_pk_in_g1(
		sigPtrs, sigLens,
		pkPtrs, pkLens,
		msgPtrs, msgLens,
		scalarPtrs,
		scalarBitsPtr,
		C.size_t(n),
		ptrOrNil(dst), C.size_t(len(dst)),
	) != 0
}

func ptrOrNil(b []byte) *C.uint8_t {
	if len(b) == 0 {
		return nil
	}
	return (*C.uint8_t)(unsafe.Pointer(&b[0]))
}

func msg32PtrOrNil(msgs [][32]byte) *C.uint8_t {
	if len(msgs) == 0 {
		return nil
	}
	return (*C.uint8_t)(unsafe.Pointer(&msgs[0][0]))
}

func makeCByteArrays(in [][]byte) (**C.uint8_t, *C.size_t, func()) {
	n := len(in)
	if n == 0 {
		return nil, nil, func() {}
	}

	ptrMem := C.malloc(C.size_t(n) * C.size_t(unsafe.Sizeof(uintptr(0))))
	lenMem := C.malloc(C.size_t(n) * C.size_t(unsafe.Sizeof(C.size_t(0))))
	if ptrMem == nil || lenMem == nil {
		if ptrMem != nil {
			C.free(ptrMem)
		}
		if lenMem != nil {
			C.free(lenMem)
		}
		return nil, nil, nil
	}

	ptrs := unsafe.Slice((**C.uint8_t)(ptrMem), n)
	lens := unsafe.Slice((*C.size_t)(lenMem), n)
	for i := 0; i < n; i++ {
		if len(in[i]) == 0 {
			ptrs[i] = nil
			lens[i] = 0
			continue
		}
		buf := C.CBytes(in[i])
		ptrs[i] = (*C.uint8_t)(buf)
		lens[i] = C.size_t(len(in[i]))
	}

	cleanup := func() {
		for i := 0; i < n; i++ {
			if ptrs[i] != nil {
				C.free(unsafe.Pointer(ptrs[i]))
			}
		}
		C.free(ptrMem)
		C.free(lenMem)
	}

	return (**C.uint8_t)(ptrMem), (*C.size_t)(lenMem), cleanup
}

func makeCSizeArray(in []uint64) (*C.size_t, func()) {
	n := len(in)
	if n == 0 {
		return nil, func() {}
	}

	mem := C.malloc(C.size_t(n) * C.size_t(unsafe.Sizeof(C.size_t(0))))
	if mem == nil {
		return nil, nil
	}
	vals := unsafe.Slice((*C.size_t)(mem), n)
	for i := 0; i < n; i++ {
		vals[i] = C.size_t(in[i])
	}
	return (*C.size_t)(mem), func() {
		C.free(mem)
	}
}
