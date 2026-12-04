//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/common"
	"github.com/OffchainLabs/prysm/v7/crypto/rand"
	"sync"
	"sync/atomic"
	"unsafe"
)

// This file is the Prysm-facing AVX backend adapter. It keeps Prysm's public
// BLS API unchanged, converts Go-managed objects into contiguous native inputs,
// and sends the resulting verification work to avxbridge.
const (
	maxPooledPKAffines      = 4096
	maxPooledSigAffines     = 4096
	maxPooledScalars64      = 4096 * 8
	maxPooledCompressedSigs = 4096 * compressedP2Bytes
)

var (
	avxPKAffinePool      sync.Pool
	avxSigAffinePool     sync.Pool
	avxScalarPool        sync.Pool
	avxCompressedSigPool sync.Pool
)

func getPKAffineBuf(n int) []blstPublicKey {
	if n <= 0 {
		return nil
	}
	if v := avxPKAffinePool.Get(); v != nil {
		buf := v.([]blstPublicKey)
		if cap(buf) >= n {
			return buf[:n]
		}
	}
	return make([]blstPublicKey, n)
}

func putPKAffineBuf(buf []blstPublicKey) {
	if buf == nil || cap(buf) > maxPooledPKAffines {
		return
	}
	avxPKAffinePool.Put(buf[:0])
}

func getSigAffineBuf(n int) []blstSignature {
	if n <= 0 {
		return nil
	}
	if v := avxSigAffinePool.Get(); v != nil {
		buf := v.([]blstSignature)
		if cap(buf) >= n {
			return buf[:n]
		}
	}
	return make([]blstSignature, n)
}

func putSigAffineBuf(buf []blstSignature) {
	if buf == nil || cap(buf) > maxPooledSigAffines {
		return
	}
	avxSigAffinePool.Put(buf[:0])
}

func getScalars64Buf(n int) []byte {
	need := n * 8
	if need <= 0 {
		return nil
	}
	if v := avxScalarPool.Get(); v != nil {
		buf := v.([]byte)
		if cap(buf) >= need {
			return buf[:need]
		}
	}
	return make([]byte, need)
}

func putScalars64Buf(buf []byte) {
	if buf == nil || cap(buf) > maxPooledScalars64 {
		return
	}
	avxScalarPool.Put(buf[:0])
}

func getCompressedSigBuf(n int) []byte {
	need := n * compressedP2Bytes
	if need <= 0 {
		return nil
	}
	if v := avxCompressedSigPool.Get(); v != nil {
		buf := v.([]byte)
		if cap(buf) >= need {
			return buf[:need]
		}
	}
	return make([]byte, need)
}

func putCompressedSigBuf(buf []byte) {
	if buf == nil || cap(buf) > maxPooledCompressedSigs {
		return
	}
	avxCompressedSigPool.Put(buf[:0])
}

func batchUncompressP2IntoAffineBuf(sigs [][]byte, out []blstSignature) bool {
	n := len(sigs)
	if n == 0 || len(out) != n {
		return false
	}

	workers := chooseAffineAggregateWorkers(n)
	done := make(chan bool, workers)
	var next atomic.Uint32
	var valid atomic.Int32
	valid.Store(1)

	for range workers {
		go func() {
			var encoded [8][compressedP2Bytes]byte

			for valid.Load() > 0 {
				start := int(next.Add(8)) - 8
				if start >= n {
					break
				}
				end := start + 8
				if end > n {
					end = n
				}
				count := end - start
				for i := 0; i < count; i++ {
					if len(sigs[start+i]) != compressedP2Bytes {
						valid.Store(0)
						done <- false
						return
					}
					copy(encoded[i][:], sigs[start+i])
				}
				if !avxbridge.P2UncompressBatch8(
					unsafe.Pointer(&encoded[0][0]),
					count,
					unsafe.Pointer(&out[start]),
				) {
					valid.Store(0)
					done <- false
					return
				}
			}
			done <- valid.Load() > 0
		}()
	}

	ok := true
	for range workers {
		if !<-done {
			ok = false
		}
	}
	return ok && valid.Load() > 0
}

// verifyWithAVXMinPk is intentionally a thin single-instance path. It uses
// already-decompressed affine inputs and does not create a batch, so benchmark
// speedups here mainly show native verification cost minus Go/cgo overhead.
func verifyWithAVXMinPk(sig *Signature, pubKey common.PublicKey, msg []byte) (bool, bool) {
	if !useAVXBackend() {
		return false, false
	}
	if activeBackend == backendOpt {
		return avxbridge.VerifyMinPkAffine4(unsafe.Pointer(sig.s), unsafe.Pointer(pubKey.(*PublicKey).p), msg, dst), true
	}
	return avxbridge.VerifyMinPkAffine(
		unsafe.Pointer(sig.s),
		unsafe.Pointer(pubKey.(*PublicKey).p),
		msg, dst,
	), true
}

// aggregateVerifyWithAVXMinPk preserves Prysm's AggregateVerify API but copies
// public keys into one contiguous affine slice before entering the native
// pairing scheduler.
func aggregateVerifyWithAVXMinPk(sig *Signature, pubKeys []common.PublicKey, msgs [][32]byte) (bool, bool) {
	if !useAVXBackend() {
		return false, false
	}
	n := len(pubKeys)
	if n == 0 || len(msgs) != n {
		return false, true
	}

	pkAffines := getPKAffineBuf(n)
	defer putPKAffineBuf(pkAffines)
	for i := range pubKeys {
		pkAffines[i] = *pubKeys[i].(*PublicKey).p
	}
	if activeBackend == backendOpt {
		return avxbridge.AggregateVerifyMinPkAffine4(unsafe.Pointer(sig.s), unsafe.Pointer(&pkAffines[0]), msgs, dst), true
	}
	return avxbridge.AggregateVerifyMinPkAffine(
		unsafe.Pointer(sig.s),
		unsafe.Pointer(&pkAffines[0]),
		msgs, dst,
	), true
}

// fastAggregateVerifyWithAVXMinPk first aggregates the G1 public keys with AVX
// batch-add workers. The final verification then falls back to the same
// single-pairing bridge used by VerifyMinPkAffine.
func fastAggregateVerifyWithAVXMinPk(sig *Signature, pubKeys []common.PublicKey, msg [32]byte) (bool, bool) {
	if !useAVXBackend() {
		return false, false
	}
	n := len(pubKeys)
	if n == 0 {
		return false, true
	}

	pkAffines := getPKAffineBuf(n)
	defer putPKAffineBuf(pkAffines)
	for i := range pubKeys {
		pkAffines[i] = *pubKeys[i].(*PublicKey).p
	}
	if activeBackend == backendOpt {
		aggPK := aggregateP1AffineValuesForFAV4(pkAffines)
		if aggPK == nil {
			return false, true
		}
		return avxbridge.VerifyMinPkAffine4(unsafe.Pointer(sig.s), unsafe.Pointer(aggPK), msg[:], dst), true
	}
	aggPK, handled := aggregateP1AffineValuesForFAVWithAVX(pkAffines, false)
	if handled {
		if aggPK == nil {
			return false, true
		}
		return avxbridge.VerifyMinPkAffine(
			unsafe.Pointer(sig.s),
			unsafe.Pointer(aggPK),
			msg[:], dst,
		), true
	}
	return avxbridge.FastAggregateVerifyMinPkAffine(
		unsafe.Pointer(sig.s),
		unsafe.Pointer(&pkAffines[0]),
		n,
		msg[:], dst,
	), true
}

// multipleVerifyWithAVXMinPk is the randomized multi-message path used by
// Prysm's VerifyMultipleSignatures API. Signatures remain compressed until the
// native range worker handles uncompression, subgroup checks, scalar
// multiplication, hash-to-curve, and Miller-loop accumulation.
func multipleVerifyWithAVXMinPk(sigs [][]byte, msgs [][32]byte, pubKeys []common.PublicKey) (bool, bool) {
	if !useAVXBackend() {
		return false, false
	}

	n := len(sigs)
	if n == 0 || len(pubKeys) != n || len(msgs) != n {
		return false, true
	}

	sigBytes := getCompressedSigBuf(n)
	defer putCompressedSigBuf(sigBytes)
	for i := range sigs {
		if len(sigs[i]) != compressedP2Bytes {
			return false, true
		}
		copy(sigBytes[i*compressedP2Bytes:], sigs[i])
	}

	pkAffines := getPKAffineBuf(n)
	defer putPKAffineBuf(pkAffines)
	for i := range pkAffines {
		pkAffines[i] = *pubKeys[i].(*PublicKey).p
	}

	scalars64 := getScalars64Buf(n)
	defer putScalars64Buf(scalars64)
	if _, err := rand.NewGenerator().Read(scalars64); err != nil {
		return false, true
	}
	for i := 0; i < n; i++ {
		base := i * 8
		allZero := true
		for j := 0; j < 8; j++ {
			if scalars64[base+j] != 0 {
				allZero = false
				break
			}
		}
		if allZero {
			scalars64[base+7] = 1
		}
	}

	if activeBackend == backendOpt {
		return avxbridge.MultipleAggregateVerifyMinPkCompressedSigs4(sigBytes, unsafe.Pointer(&pkAffines[0]), msgs, scalars64, dst), true
	}
	return avxbridge.MultipleAggregateVerifyMinPkCompressedSigs(
		sigBytes,
		unsafe.Pointer(&pkAffines[0]),
		msgs,
		scalars64,
		dst,
	), true
}

// sigInGroup is SigValidate(false) for a decoded signature (infinity
// accepted). Under opt the subgroup check runs on opt.
func sigInGroup(s *blstSignature) bool {
	if activeBackend == backendOpt && avxbridge.Available() {
		return avxbridge.P2SigInGroupOpt(unsafe.Pointer(s))
	}
	return s.SigValidate(false)
}
