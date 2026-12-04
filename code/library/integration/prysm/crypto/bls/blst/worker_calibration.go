//go:build ((linux && amd64) || (linux && arm64) || (darwin && amd64) || (darwin && arm64) || (windows && amd64)) && !blst_disabled

package blst

import (
	"runtime"
	"time"
)

// Start-up calibration of the VerifyMultipleSignatures worker count (opt-in,
// PRYSM_AVX_BATCH_WORKERS=calibrate). For every calibrated batch size it times
// each distinct native range plan that a worker cap of 1..min(GOMAXPROCS, n)
// produces, including Prysm's default min(GOMAXPROCS, n) plan, on synthetic
// valid batches built from freshly generated keys and public messages. Every
// round times all plans of every size once, plans of one size back to back, so a
// plan is compared with the default of the same round and the rounds of one size
// are spread over the whole calibration: a plan replaces the default only if its median per-round time
// ratio to the default is below 1/(1+Margin) and it beats the default in at
// least MinWins rounds; among such plans the lowest median ratio wins. The result is a
// batch-size -> worker-count table that the range former consults; sizes that
// are not calibrated, and every call before calibration finishes, use the
// default plan. Calibration never sees client inputs.

// WorkerCalibrationConfig controls one calibration run.
type WorkerCalibrationConfig struct {
	Sizes     []int         // batch sizes to calibrate (each >= 1)
	Rounds    int           // interleaved timing rounds per candidate plan; the median is used
	MinSample time.Duration // minimum wall time of one timed sample
	Warmup    int           // untimed calls immediately before every timed sample (worker threads start warm)
	Margin    float64       // a non-default plan must be faster than the default by this fraction
	MinWins   int           // ... and faster than the default in at least this many of the Rounds paired rounds
}

// CalibrationCandidate is one distinct range plan at a batch size.
type CalibrationCandidate struct {
	Workers  int       `json:"workers"`
	Ranges   []int     `json:"ranges"`
	Merged   bool      `json:"merged"`
	Default  bool      `json:"default"`
	MedianNs float64   `json:"median_ns"`
	Calls    int       `json:"calls_per_sample"`
	Samples  []float64 `json:"samples_ns"`             // per round, in round order
	Ratio    float64   `json:"median_ratio,omitempty"` // median over rounds of this plan's time / the default's time
	Wins     int       `json:"wins,omitempty"`         // rounds in which this plan beat the default
}

// CalibrationEntry is the decision for one batch size.
type CalibrationEntry struct {
	N              int                    `json:"n"`
	DefaultWorkers int                    `json:"default_workers"`
	Workers        int                    `json:"workers"` // 0 = default plan kept
	DefaultNs      float64                `json:"default_ns"`
	ChosenNs       float64                `json:"chosen_ns"`
	Candidates     []CalibrationCandidate `json:"candidates"`
}

// WorkerCalibration is the outcome of one calibration run.
type WorkerCalibration struct {
	Backend    string             `json:"backend"`
	GOMAXPROCS int                `json:"gomaxprocs"`
	Rounds     int                `json:"rounds"`
	MinSample  time.Duration      `json:"min_sample_ns"`
	Warmup     int                `json:"warmup"`
	Margin     float64            `json:"margin"`
	MinWins    int                `json:"min_wins"`
	Setup      time.Duration      `json:"setup_ns"` // synthetic batch generation
	Wall       time.Duration      `json:"wall_ns"`  // whole calibration, including setup
	Entries    []CalibrationEntry `json:"entries"`
	Table      []int              `json:"table"` // index = batch size, 0 = default
}

// DefaultCalibrationSizes returns every size from 2 to max(2*procs, 16) (capped
// at 128), then 24, 32, 48, 64, 96, and 128 above that. Size 1 has one plan.
func DefaultCalibrationSizes(procs int) []int {
	dense := 2 * procs
	if dense < 16 {
		dense = 16
	}
	if dense > 128 {
		dense = 128
	}
	sizes := make([]int, 0, dense+6)
	for n := 2; n <= dense; n++ {
		sizes = append(sizes, n)
	}
	for _, n := range []int{24, 32, 48, 64, 96, 128} {
		if n > dense {
			sizes = append(sizes, n)
		}
	}
	return sizes
}

// DefaultWorkerCalibrationConfig is the configuration used at start-up.
func DefaultWorkerCalibrationConfig() WorkerCalibrationConfig {
	return WorkerCalibrationConfig{
		Sizes:     DefaultCalibrationSizes(runtime.GOMAXPROCS(0)),
		Rounds:    7,
		MinSample: 10 * time.Millisecond,
		Warmup:    1,
		Margin:    0.03,
		MinWins:   6,
	}
}
