//go:build linux && amd64 && !blst_disabled && !bazel

package blst

import (
	"errors"
	"fmt"
	"os"
	"runtime"
	"slices"
	"sort"
	"strings"
	"time"
	"unsafe"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	"github.com/OffchainLabs/prysm/v7/crypto/rand"
	"github.com/sirupsen/logrus"
)

var workerCalibration struct {
	done   chan struct{}
	result *WorkerCalibration
	err    error
}

// The calibration starts in the background when the AVX backend is active and
// PRYSM_AVX_BATCH_WORKERS=calibrate; until it has installed its table every
// VerifyMultipleSignatures call uses the default plan.
func init() {
	if strings.TrimSpace(os.Getenv(avxbridge.BatchWorkersEnv)) != avxbridge.BatchWorkersCalibrate || !useAVXBackend() {
		return
	}
	workerCalibration.done = make(chan struct{})
	go func() {
		defer close(workerCalibration.done)
		res, err := CalibrateMAVWorkers(DefaultWorkerCalibrationConfig())
		workerCalibration.result, workerCalibration.err = res, err
		if err != nil {
			logrus.WithError(err).Warn("AVX worker calibration failed; keeping the default worker plan")
			return
		}
		avxbridge.SetMAVWorkerTable(res.Table)
		changed := 0
		for _, e := range res.Entries {
			if e.Workers != 0 {
				changed++
			}
		}
		logrus.WithFields(logrus.Fields{
			"backend": res.Backend, "gomaxprocs": res.GOMAXPROCS, "sizes": len(res.Entries),
			"non_default": changed, "duration": res.Wall,
		}).Info("AVX worker calibration finished")
	}()
}

// WaitWorkerCalibration blocks until the start-up calibration has finished and
// returns its outcome; it returns (nil, nil) when no calibration was started.
func WaitWorkerCalibration() (*WorkerCalibration, error) {
	if workerCalibration.done == nil {
		return nil, nil
	}
	<-workerCalibration.done
	return workerCalibration.result, workerCalibration.err
}

type calibrationPlan struct {
	cand CalibrationCandidate
	key  string
	ns   []float64
}

// CalibrateMAVWorkers runs one calibration with the active AVX backend and
// returns the table without installing it.
func CalibrateMAVWorkers(cfg WorkerCalibrationConfig) (*WorkerCalibration, error) {
	if !useAVXBackend() {
		return nil, errors.New("worker calibration needs the avx or opt backend")
	}
	if len(cfg.Sizes) == 0 || cfg.Rounds < 1 {
		return nil, errors.New("worker calibration: empty size list or no rounds")
	}
	start := time.Now()
	maxN := slices.Max(cfg.Sizes)
	if slices.Min(cfg.Sizes) < 1 {
		return nil, errors.New("worker calibration: batch sizes must be positive")
	}

	// Synthetic public inputs: fresh keys and distinct public messages.
	sigs := make([]byte, maxN*compressedP2Bytes)
	pks := make([]blstPublicKey, maxN)
	msgs := make([][32]byte, maxN)
	for i := 0; i < maxN; i++ {
		sk, err := RandKey()
		if err != nil {
			return nil, err
		}
		msg := [32]byte{'w', 'o', 'r', 'k', 'e', 'r', '-', 'c', 'a', 'l', 'i', 'b', byte(i), byte(i >> 8)}
		copy(sigs[i*compressedP2Bytes:], sk.Sign(msg[:]).Marshal())
		pks[i] = *sk.PublicKey().(*PublicKey).p
		msgs[i] = msg
	}
	scalars := make([]byte, maxN*8)
	if _, err := rand.NewGenerator().Read(scalars); err != nil {
		return nil, err
	}
	for i := 0; i < maxN; i++ {
		if slices.Equal(scalars[i*8:i*8+8], make([]byte, 8)) {
			scalars[i*8+7] = 1
		}
	}
	setup := time.Since(start)

	opt := activeBackend == backendOpt
	procs := runtime.GOMAXPROCS(0)
	verify := func(n, workers int) bool {
		return avxbridge.MultipleAggregateVerifyMinPkCompressedSigsWorkers(
			sigs[:n*compressedP2Bytes], unsafe.Pointer(&pks[0]), msgs[:n], scalars[:n*8], dst, opt, workers)
	}

	res := &WorkerCalibration{
		Backend: activeBackend, GOMAXPROCS: procs, Rounds: cfg.Rounds, MinSample: cfg.MinSample, Warmup: cfg.Warmup,
		Margin: cfg.Margin, MinWins: cfg.MinWins, Setup: setup, Table: make([]int, maxN+1),
	}
	sizes := append([]int(nil), cfg.Sizes...)
	sort.Ints(sizes)
	type sizeState struct {
		n, def int
		plans  []*calibrationPlan
	}
	var states []*sizeState
	for _, n := range slices.Compact(sizes) {
		def := avxbridge.DefaultMAVWorkers(n)
		defSizes, defMerged := avxbridge.MAVPlanSizes(n, def)
		defKey := fmt.Sprint(defMerged, defSizes)
		st := &sizeState{n: n, def: def}
		st.plans = []*calibrationPlan{{cand: CalibrationCandidate{Workers: def, Ranges: defSizes, Merged: defMerged, Default: true}, key: defKey}}
		seen := map[string]bool{defKey: true}
		for w := 1; w <= min(procs, n); w++ {
			sz, merged := avxbridge.MAVPlanSizes(n, w)
			key := fmt.Sprint(merged, sz)
			if seen[key] {
				continue
			}
			seen[key] = true
			st.plans = append(st.plans, &calibrationPlan{cand: CalibrationCandidate{Workers: w, Ranges: sz, Merged: merged}, key: key})
		}
		// Warm-up and calls per sample, so that one sample lasts >= MinSample.
		for _, p := range st.plans {
			t0 := time.Now()
			if !verify(n, p.cand.Workers) {
				return nil, fmt.Errorf("worker calibration: synthetic batch n=%d workers=%d rejected", n, p.cand.Workers)
			}
			el := time.Since(t0)
			calls := 1
			if el > 0 && el < cfg.MinSample {
				calls = int((cfg.MinSample + el - 1) / el)
			}
			p.cand.Calls = calls
		}
		states = append(states, st)
	}
	// Round-major order: every round visits every size once (the starting size and
	// the plan order rotate), so the rounds of one size are spread over the whole
	// calibration and a disturbance lasting a second or two reaches at most one of
	// them; within a round each plan is timed next to the default it is compared with.
	for r := 0; r < cfg.Rounds; r++ {
		for si := range states {
			st := states[(si+r)%len(states)]
			for i := range st.plans {
				p := st.plans[(i+r)%len(st.plans)]
				for c := 0; c < cfg.Warmup; c++ {
					if !verify(st.n, p.cand.Workers) {
						return nil, fmt.Errorf("worker calibration: synthetic batch n=%d workers=%d rejected", st.n, p.cand.Workers)
					}
				}
				t0 := time.Now()
				for c := 0; c < p.cand.Calls; c++ {
					if !verify(st.n, p.cand.Workers) {
						return nil, fmt.Errorf("worker calibration: synthetic batch n=%d workers=%d rejected", st.n, p.cand.Workers)
					}
				}
				p.ns = append(p.ns, float64(time.Since(t0).Nanoseconds())/float64(p.cand.Calls))
			}
		}
	}
	median := func(v []float64) float64 {
		c := append([]float64(nil), v...)
		sort.Float64s(c)
		return c[len(c)/2]
	}
	for _, st := range states {
		n, plans := st.n, st.plans
		entry := CalibrationEntry{N: n, DefaultWorkers: st.def}
		base := plans[0].ns
		var best *calibrationPlan
		for i, p := range plans {
			p.cand.Samples = p.ns
			p.cand.MedianNs = median(p.ns)
			if i > 0 {
				ratios := make([]float64, len(p.ns))
				for r := range p.ns {
					ratios[r] = p.ns[r] / base[r]
					if ratios[r] < 1 {
						p.cand.Wins++
					}
				}
				p.cand.Ratio = median(ratios)
				if p.cand.Ratio < 1/(1+cfg.Margin) && p.cand.Wins >= cfg.MinWins && (best == nil || p.cand.Ratio < best.cand.Ratio) {
					best = p
				}
			}
			entry.Candidates = append(entry.Candidates, p.cand)
		}
		entry.DefaultNs = plans[0].cand.MedianNs
		entry.ChosenNs = entry.DefaultNs
		if best != nil {
			entry.Workers = best.cand.Workers
			entry.ChosenNs = best.cand.MedianNs
			res.Table[n] = best.cand.Workers
		}
		res.Entries = append(res.Entries, entry)
	}
	res.Wall = time.Since(start)
	return res, nil
}
