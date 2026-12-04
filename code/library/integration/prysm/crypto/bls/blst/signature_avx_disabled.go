//go:build !linux || !amd64 || blst_disabled || bazel

package blst

import "github.com/OffchainLabs/prysm/v7/crypto/bls/common"

func verifyWithAVXMinPk(_ *Signature, _ common.PublicKey, _ []byte) (bool, bool) {
	return false, false
}

func aggregateVerifyWithAVXMinPk(_ *Signature, _ []common.PublicKey, _ [][32]byte) (bool, bool) {
	return false, false
}

func fastAggregateVerifyWithAVXMinPk(_ *Signature, _ []common.PublicKey, _ [32]byte) (bool, bool) {
	return false, false
}

func multipleVerifyWithAVXMinPk(_ [][]byte, _ [][32]byte, _ []common.PublicKey) (bool, bool) {
	return false, false
}

func sigInGroup(s *blstSignature) bool {
	return s.SigValidate(false)
}
