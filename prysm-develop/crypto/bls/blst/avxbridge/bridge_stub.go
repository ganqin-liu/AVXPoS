//go:build !linux || !amd64 || blst_disabled

package avxbridge

func Available() bool {
	return false
}

func VerifyMinPk(_ []byte, _ []byte, _ []byte, _ []byte) bool {
	return false
}

func AggregateVerifyMinPk(_ []byte, _ [][]byte, _ [][]byte, _ []byte) bool {
	return false
}

func FastAggregateVerifyMinPk(_ []byte, _ [][]byte, _ []byte, _ []byte) bool {
	return false
}

func MultipleAggregateVerifyMinPk(_ [][]byte, _ [][]byte, _ [][]byte, _ []byte) bool {
	return false
}
