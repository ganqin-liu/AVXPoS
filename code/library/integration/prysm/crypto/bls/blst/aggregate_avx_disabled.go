//go:build !linux || !amd64 || blst_disabled || bazel

package blst

func aggregateP1AffineValuesWithAVX(_ []blstPublicKey, _ bool) (*blstPublicKey, bool) {
	return nil, false
}

func aggregateP2AffineValuesWithAVX(_ []blstSignature, _ bool) (*blstSignature, bool) {
	return nil, false
}

func aggregateP1PointersWithAVX(_ []*blstPublicKey, _ bool) (*blstPublicKey, bool) {
	return nil, false
}

func aggregateP2PointersWithAVX(_ []*blstSignature, _ bool) (*blstSignature, bool) {
	return nil, false
}

func uncompressP1MissesWithAVX(_ [][]byte, _ []int, _ []*blstPublicKey) (bool, bool) {
	return false, false
}
