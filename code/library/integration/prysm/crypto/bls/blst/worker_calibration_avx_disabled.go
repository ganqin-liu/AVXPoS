//go:build ((linux && amd64) || (linux && arm64) || (darwin && amd64) || (darwin && arm64) || (windows && amd64)) && !blst_disabled && (!linux || !amd64 || bazel)

package blst

import "errors"

// WaitWorkerCalibration returns (nil, nil): this build has no AVX backend.
func WaitWorkerCalibration() (*WorkerCalibration, error) { return nil, nil }

// CalibrateMAVWorkers is unavailable without the AVX backend.
func CalibrateMAVWorkers(WorkerCalibrationConfig) (*WorkerCalibration, error) {
	return nil, errors.New("worker calibration needs the AVX backend")
}
