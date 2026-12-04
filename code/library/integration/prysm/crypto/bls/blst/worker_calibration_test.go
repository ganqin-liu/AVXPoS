//go:build linux && amd64 && !blst_disabled && !bazel

package blst_test

import (
	"encoding/json"
	"fmt"
	"os"
	"runtime"
	"slices"
	"strconv"
	"strings"
	"sync"
	"syscall"
	"testing"
	"time"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/common"
	"github.com/OffchainLabs/prysm/v7/testing/require"
)

func skipUnlessAVX(tb testing.TB) {
	tb.Helper()
	if blst.ActiveBackend() == "blst" {
		tb.Skip("needs PRYSM_BLS_BACKEND=avx or opt on a supported host")
	}
}

func calibrationBatch(tb testing.TB, n int, tag byte) ([][]byte, [][32]byte, []common.PublicKey) {
	tb.Helper()
	sigs := make([][]byte, 0, n)
	msgs := make([][32]byte, 0, n)
	pks := make([]common.PublicKey, 0, n)
	for i := 0; i < n; i++ {
		msg := [32]byte{'c', 'a', 'l', '-', 't', 'e', 's', 't', tag, byte(i), byte(i >> 8)}
		sk, err := blst.RandKey()
		require.NoError(tb, err)
		sigs = append(sigs, sk.Sign(msg[:]).Marshal())
		msgs = append(msgs, msg)
		pks = append(pks, sk.PublicKey())
	}
	return sigs, msgs, pks
}

// TestWorkerCalibration_Small runs a short calibration and checks the table.
func TestWorkerCalibration_Small(t *testing.T) {
	skipUnlessAVX(t)
	res, err := blst.CalibrateMAVWorkers(blst.WorkerCalibrationConfig{
		Sizes: []int{2, 3, 5, 9}, Rounds: 3, MinSample: 200 * time.Microsecond, Warmup: 1, Margin: 0.03, MinWins: 2,
	})
	require.NoError(t, err)
	require.Equal(t, 10, len(res.Table))
	require.Equal(t, 4, len(res.Entries))
	for _, e := range res.Entries {
		require.Equal(t, true, e.Workers >= 0 && e.Workers <= e.N, fmt.Sprintf("n=%d workers=%d", e.N, e.Workers))
		require.Equal(t, e.Workers, res.Table[e.N])
		require.Equal(t, true, e.Candidates[0].Default)
		seen := map[string]bool{}
		for _, c := range e.Candidates {
			key := fmt.Sprint(c.Merged, c.Ranges)
			require.Equal(t, false, seen[key], "duplicate plan "+key)
			seen[key] = true
			sum := 0
			for _, r := range c.Ranges {
				sum += r
			}
			require.Equal(t, e.N, sum)
		}
	}
}

// TestWorkerCalibration_TablePreservesVerdicts checks valid and invalid batches
// under an installed table while the table is replaced concurrently.
func TestWorkerCalibration_TablePreservesVerdicts(t *testing.T) {
	skipUnlessAVX(t)
	t.Setenv(avxbridge.BatchWorkersEnv, avxbridge.BatchWorkersCalibrate)
	defer avxbridge.SetMAVWorkerTable(nil)
	tables := [][]int{nil, {0, 0, 1, 1, 2, 2, 3, 3, 4, 1}, {0, 0, 2, 3, 4, 5, 6, 7, 8, 9}, {0, 0, 1, 1, 1, 1, 1, 1, 1, 1}}
	stop := make(chan struct{})
	var wg sync.WaitGroup
	wg.Add(1)
	go func() {
		defer wg.Done()
		for i := 0; ; i++ {
			select {
			case <-stop:
				return
			default:
				avxbridge.SetMAVWorkerTable(tables[i%len(tables)])
				time.Sleep(50 * time.Microsecond)
			}
		}
	}()
	for n := 1; n <= 12; n++ {
		sigs, msgs, pks := calibrationBatch(t, n, 'v')
		for rep := 0; rep < 3; rep++ {
			ok, err := blst.VerifyMultipleSignatures(sigs, msgs, pks)
			require.NoError(t, err)
			require.Equal(t, true, ok, fmt.Sprintf("valid n=%d", n))
			bad := append([][32]byte(nil), msgs...)
			bad[(n*rep)%n][31] ^= 1
			ok, err = blst.VerifyMultipleSignatures(sigs, bad, pks)
			require.NoError(t, err)
			require.Equal(t, false, ok, fmt.Sprintf("invalid n=%d", n))
		}
	}
	close(stop)
	wg.Wait()
}

// TestWorkerCalibration_Report runs the start-up configuration once and writes
// the result (plus process CPU time) as JSON to $PRYSM_CAL_REPORT.
func TestWorkerCalibration_Report(t *testing.T) {
	out := os.Getenv("PRYSM_CAL_REPORT")
	if out == "" {
		t.Skip("set PRYSM_CAL_REPORT=<file>")
	}
	skipUnlessAVX(t)
	var r0, r1 syscall.Rusage
	require.NoError(t, syscall.Getrusage(syscall.RUSAGE_SELF, &r0))
	cfg := blst.DefaultWorkerCalibrationConfig()
	if v, err := time.ParseDuration(os.Getenv("PRYSM_CAL_MIN_SAMPLE")); err == nil {
		cfg.MinSample = v
	}
	if v, err := strconv.Atoi(os.Getenv("PRYSM_CAL_WARMUP")); err == nil {
		cfg.Warmup = v
	}
	if v, err := strconv.Atoi(os.Getenv("PRYSM_CAL_ROUNDS")); err == nil && v > 0 {
		cfg.Rounds = v
	}
	if v, err := strconv.Atoi(os.Getenv("PRYSM_CAL_MIN_WINS")); err == nil && v >= 0 {
		cfg.MinWins = v
	}
	if s := os.Getenv("PRYSM_CAL_SIZES"); s != "" {
		cfg.Sizes = parseSizes(s)
	}
	res, err := blst.CalibrateMAVWorkers(cfg)
	require.NoError(t, err)
	require.NoError(t, syscall.Getrusage(syscall.RUSAGE_SELF, &r1))
	cpu := func(r syscall.Rusage) float64 {
		return float64(r.Utime.Nano()+r.Stime.Nano()) / 1e9
	}
	doc := struct {
		*blst.WorkerCalibration
		CPUSeconds float64 `json:"cpu_seconds"`
	}{res, cpu(r1) - cpu(r0)}
	b, err := json.MarshalIndent(doc, "", " ")
	require.NoError(t, err)
	require.NoError(t, os.WriteFile(out, b, 0o644))
	t.Logf("calibration: %d sizes in %v (cpu %.2fs), table %v", len(res.Entries), res.Wall, doc.CPUSeconds, res.Table)
}

func calibrationSweepSizes() []int {
	if s := os.Getenv("PRYSM_CAL_SWEEP_SIZES"); s != "" {
		return parseSizes(s)
	}
	return append([]int{1}, blst.DefaultCalibrationSizes(runtime.GOMAXPROCS(0))...)
}

// BenchmarkVMSWorkerSweep is the exhaustive ground truth for the calibration:
// for every size it times Prysm's default plan and every distinct plan that a
// worker cap of 1..min(GOMAXPROCS, n) produces, through the public
// VerifyMultipleSignatures API (sizes from $PRYSM_CAL_SWEEP_SIZES).
func BenchmarkVMSWorkerSweep(b *testing.B) {
	skipUnlessAVX(b)
	sizes := calibrationSweepSizes()
	maxN := 0
	for _, n := range sizes {
		maxN = max(maxN, n)
	}
	sigs, msgs, pks := calibrationBatch(b, maxN, 's')
	procs := runtime.GOMAXPROCS(0)
	run := func(name string, n int, env string) {
		b.Run(name, func(b *testing.B) {
			if env == "" {
				require.NoError(b, os.Unsetenv(avxbridge.BatchWorkersEnv))
			} else {
				b.Setenv(avxbridge.BatchWorkersEnv, env)
			}
			b.ReportAllocs()
			b.ResetTimer()
			for b.Loop() {
				ok, err := blst.VerifyMultipleSignatures(sigs[:n], msgs[:n], pks[:n])
				if err != nil || !ok {
					b.Fatalf("could not verify signature batch: ok=%v err=%v", ok, err)
				}
			}
			b.ReportMetric(float64(n), "inputs/op")
		})
	}
	for _, n := range sizes {
		def := avxbridge.DefaultMAVWorkers(n)
		ds, dm := avxbridge.MAVPlanSizes(n, def)
		run(fmt.Sprintf("n=%d/default/w=%d/plan=%s", n, def, planName(ds, dm)), n, "")
		seen := map[string]bool{fmt.Sprint(dm, ds): true}
		for w := 1; w <= min(procs, n); w++ {
			sz, merged := avxbridge.MAVPlanSizes(n, w)
			if key := fmt.Sprint(merged, sz); !seen[key] {
				seen[key] = true
				run(fmt.Sprintf("n=%d/cap/w=%d/plan=%s", n, w, planName(sz, merged)), n, strconv.Itoa(w))
			}
		}
	}
}

func planName(sizes []int, merged bool) string {
	parts := make([]string, len(sizes))
	for i, s := range sizes {
		parts[i] = strconv.Itoa(s)
	}
	if !merged {
		return "single" + parts[0]
	}
	return strings.Join(parts, "+")
}

// BenchmarkVMSPolicy times VerifyMultipleSignatures through the public API.
// Started with PRYSM_AVX_BATCH_WORKERS=calibrate, it waits for the start-up
// calibration and then, for every size, times the default and the calibrated
// policy in the same process (the variable is read per call). Go repeats a leaf
// benchmark -test.count times back to back, so run with -test.count 1: the
// $PRYSM_CAL_POLICY_REPS repetitions (default 5) are interleaved here instead,
// with the order reversed on every other repetition (ABBA), so slow drift such
// as thermal throttling affects both policies alike. Without calibration it
// times the policy the process was started with (e.g. blst). Sizes from
// $PRYSM_CAL_POLICY_SIZES.
func BenchmarkVMSPolicy(b *testing.B) {
	res, err := blst.WaitWorkerCalibration()
	require.NoError(b, err)
	policies := []string{os.Getenv(avxbridge.BatchWorkersEnv)}
	if res != nil {
		b.Logf("calibration: %v, table %v", res.Wall, res.Table)
		policies = []string{"", avxbridge.BatchWorkersCalibrate}
	}
	reps := 5
	if v, err := strconv.Atoi(os.Getenv("PRYSM_CAL_POLICY_REPS")); err == nil && v > 0 {
		reps = v
	}
	sizes := []int{1, 2, 3, 4, 6, 8, 12, 16, 24, 32}
	if s := os.Getenv("PRYSM_CAL_POLICY_SIZES"); s != "" {
		sizes = parseSizes(s)
	}
	maxN := 0
	for _, n := range sizes {
		maxN = max(maxN, n)
	}
	sigs, msgs, pks := calibrationBatch(b, maxN, 'p')
	for _, n := range sizes {
		for rep := 0; rep < reps; rep++ {
			order := policies
			if rep%2 == 1 {
				order = slices.Clone(policies)
				slices.Reverse(order)
			}
			for _, pol := range order {
				name := pol
				if name == "" {
					name = "default"
				}
				b.Run(fmt.Sprintf("backend=%s/n=%d/policy=%s", blst.ActiveBackend(), n, name), func(b *testing.B) {
					b.Setenv(avxbridge.BatchWorkersEnv, pol)
					b.ReportAllocs()
					b.ResetTimer()
					for b.Loop() {
						ok, err := blst.VerifyMultipleSignatures(sigs[:n], msgs[:n], pks[:n])
						if err != nil || !ok {
							b.Fatalf("could not verify signature batch: ok=%v err=%v", ok, err)
						}
					}
					b.ReportMetric(float64(n), "inputs/op")
				})
			}
		}
	}
}

func parseSizes(s string) []int {
	var sizes []int
	for _, f := range strings.Split(s, ",") {
		if v, err := strconv.Atoi(strings.TrimSpace(f)); err == nil && v > 0 {
			sizes = append(sizes, v)
		}
	}
	return sizes
}
