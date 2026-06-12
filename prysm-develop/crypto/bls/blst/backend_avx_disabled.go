//go:build !linux || !amd64 || blst_disabled || bazel

package blst

func avxBackendAvailable() bool {
	return false
}
