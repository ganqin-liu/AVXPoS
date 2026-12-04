//go:build linux && amd64 && !blst_disabled

package avxbridge

/*
#cgo CFLAGS: -I${SRCDIR}/../../../../../../include
#cgo LDFLAGS: ${SRCDIR}/../../../../../../build/go/libavxpos4_vms8.a
#cgo opttest CFLAGS: -DAVXPOS4_BRIDGE_TEST
#include "bridge4.h"
*/
import "C"

import (
	"unsafe"

	// Supply the host BLST C symbols even when avxbridge is tested directly.
	_ "github.com/supranational/blst/bindings/go"
)

// The new backend has the same explicit ISA gate as the bridge. Its build/go
// archive is compiled with that ISA list, without -march=native.
func VerifyMinPkAffine4(sig, pk unsafe.Pointer, msg, dst []byte) bool {
	if !Available() || sig == nil || pk == nil {
		return false
	}
	return C.opt_verify_affine((*C.blst_p1_affine)(pk), (*C.blst_p2_affine)(sig), ptrOrNil(msg), C.size_t(len(msg)), ptrOrNil(dst), C.size_t(len(dst))) != 0
}

func FastAggregateVerifyMinPkAffine4(sig, pks unsafe.Pointer, n int, msg, dst []byte) bool {
	if !Available() || sig == nil || pks == nil || n <= 0 {
		return false
	}
	return C.opt_fav_affine((*C.blst_p1_affine)(pks), C.size_t(n), (*C.blst_p2_affine)(sig), ptrOrNil(msg), C.size_t(len(msg)), ptrOrNil(dst), C.size_t(len(dst))) != 0
}

func SumP1Affine4(points unsafe.Pointer, n int, out unsafe.Pointer) bool {
	if !Available() || points == nil || out == nil || n <= 0 {
		return false
	}
	return C.opt_sum_p1((*C.blst_p1_affine)(points), C.size_t(n), (*C.blst_p1_affine)(out)) != 0
}

// P1Accumulator4 owns only C numeric storage; it retains no Go input pointer.
// Its methods require exclusive ownership, except independent objects may run
// concurrently. Finish preserves the accumulator and Free is idempotent.
type P1Accumulator4 struct{ ptr unsafe.Pointer }

func NewP1Accumulator4(points unsafe.Pointer, n int) *P1Accumulator4 {
	if !Available() || points == nil || n <= 0 {
		return nil
	}
	p := C.opt_p1_accumulator_new((*C.blst_p1_affine)(points), C.size_t(n))
	if p == nil {
		return nil
	}
	return &P1Accumulator4{ptr: p}
}

func (p *P1Accumulator4) Merge(rhs *P1Accumulator4) bool {
	return p != nil && rhs != nil && p.ptr != nil && rhs.ptr != nil && C.opt_p1_accumulator_merge(p.ptr, rhs.ptr) != 0
}

func (p *P1Accumulator4) Finish(out unsafe.Pointer) bool {
	return p != nil && p.ptr != nil && out != nil && C.opt_p1_accumulator_finish((*C.blst_p1_affine)(out), p.ptr) != 0
}

func (p *P1Accumulator4) Free() {
	if p != nil && p.ptr != nil {
		C.opt_p1_accumulator_free(p.ptr)
		p.ptr = nil
	}
}

func newPairingCtxBackend(dst []byte, opt bool) *pairingCtx {
	if opt && !Available() {
		return nil
	}
	p := newPairingCtx(dst)
	if p != nil {
		p.opt = opt
	}
	return p
}

func (p *pairingCtx) commit() bool {
	if p == nil || p.ptr == nil {
		return false
	}
	if p.opt {
		return C.opt_commit(p.ptr) != 0
	}
	return C.avx_pairing_commit_ctx(p.ptr) != 0
}

func (p *pairingCtx) finalverify4() bool {
	return p != nil && p.ptr != nil && C.opt_finalverify(p.ptr) != 0
}

func compressedMultipleRangeIntoCtx4(ctx *pairingCtx, sigs96 []byte, pks unsafe.Pointer, msgs [][32]byte, scalars []byte, start, end int) bool {
	return C.opt_accumulate(ctx.ptr, p1AffineAt(pks, start),
		(*C.uint8_t)(unsafe.Pointer(&sigs96[start*p2CompressedBytes])),
		(*C.uint8_t)(unsafe.Pointer(&msgs[start][0])),
		(*C.uint8_t)(unsafe.Pointer(&scalars[start*8])), C.size_t(end-start)) != 0
}

func aggregateRangeIntoCtx4(ctx *pairingCtx, pks unsafe.Pointer, msgs [][32]byte, start, end int, sig *C.blst_p2_affine) bool {
	return C.opt_aggregate_range(ctx.ptr, p1AffineAt(pks, start), sig,
		(*C.uint8_t)(unsafe.Pointer(&msgs[start][0])), C.size_t(end-start)) != 0
}

// AggregateVerifyMinPkAffine4 is AggregateVerifyMinPkAffine on the opt
// route: same worker split, contexts and merge; opt hashes and Miller blocks.
func AggregateVerifyMinPkAffine4(sig, pks unsafe.Pointer, msgs [][32]byte, dst []byte) bool {
	if !Available() {
		return false
	}
	return aggregateVerifyMinPkAffine(sig, pks, msgs, dst, true)
}

func MultipleAggregateVerifyMinPkCompressedSigs4(sigs96 []byte, pks unsafe.Pointer, msgs [][32]byte, scalars, dst []byte) bool {
	if !Available() {
		return false
	}
	return multipleAggregateVerifyMinPkCompressedSigs(sigs96, pks, msgs, scalars, dst, true)
}

// P2UncompressUpTo8Opt decompresses 1..8 compressed G2 points with the opt
// two/four/eight-way decoders (BLST for a single point). Same contract as
// P2UncompressBatch8: canonical affine output, infinity decodes to zero, no
// subgroup check, false if any encoding is invalid.
func P2UncompressUpTo8Opt(encoded unsafe.Pointer, n int, out unsafe.Pointer) bool {
	if !Available() || encoded == nil || out == nil || n <= 0 || n > 8 {
		return false
	}
	return C.opt_p2_uncompress_upto8((*C.blst_p2_affine)(out), (*C.uint8_t)(encoded), C.size_t(n)) != 0
}

// P2AffinesGroupcheckOpt checks 1..8 on-curve affine G2 points with the opt
// subgroup checks; true iff every point is a non-infinity subgroup member.
func P2AffinesGroupcheckOpt(points unsafe.Pointer, n int) bool {
	if !Available() || points == nil || n <= 0 || n > 8 {
		return false
	}
	return C.opt_p2_groupcheck_upto8((*C.blst_p2_affine)(points), C.size_t(n)) != 0
}

// P1AffinesGroupcheckOpt is the G1 counterpart of P2AffinesGroupcheckOpt.
func P1AffinesGroupcheckOpt(points unsafe.Pointer, n int) bool {
	if !Available() || points == nil || n <= 0 || n > 8 {
		return false
	}
	return C.opt_p1_groupcheck_upto8((*C.blst_p1_affine)(points), C.size_t(n)) != 0
}

// P2SigInGroupOpt has BLST SigValidate(false) semantics for a decoded,
// on-curve signature: infinity is accepted, otherwise the opt subgroup check.
func P2SigInGroupOpt(sig unsafe.Pointer) bool {
	if !Available() || sig == nil {
		return false
	}
	return C.opt_p2_sig_in_group((*C.blst_p2_affine)(sig)) != 0
}
