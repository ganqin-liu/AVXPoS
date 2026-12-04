//go:build linux && amd64 && !blst_disabled

package avxbridge

import (
	"runtime"
	"testing"
)

func TestChooseMAVBatchWorkersCalibrated(t *testing.T) {
	procs := runtime.GOMAXPROCS(0)
	def := func(n int) int { return min(procs, n) }
	defer SetMAVWorkerTable(nil)
	SetMAVWorkerTable([]int{0, 0, 5, 0, 2})

	t.Setenv(BatchWorkersEnv, "")
	for n := 1; n <= 6; n++ {
		if got := chooseMAVBatchWorkers(n); got != def(n) {
			t.Fatalf("unset env: n=%d got %d want default %d", n, got, def(n))
		}
	}
	t.Setenv(BatchWorkersEnv, BatchWorkersCalibrate)
	want := map[int]int{1: def(1), 2: 2, 3: def(3), 4: 2, 5: def(5), 100: def(100)}
	for n, w := range want {
		if got := chooseMAVBatchWorkers(n); got != w {
			t.Fatalf("calibrate: n=%d got %d want %d", n, got, w)
		}
	}
	SetMAVWorkerTable(nil)
	if got := chooseMAVBatchWorkers(4); got != def(4) {
		t.Fatalf("calibrate without table: got %d want %d", got, def(4))
	}
	t.Setenv(BatchWorkersEnv, "3")
	if got := chooseMAVBatchWorkers(8); got != 3 {
		t.Fatalf("integer override: got %d", got)
	}
}

func TestMAVPlanSizes(t *testing.T) {
	for n := 1; n <= 64; n++ {
		for w := 1; w <= n; w++ {
			sizes, merged := MAVPlanSizes(n, w)
			sum := 0
			for _, s := range sizes {
				sum += s
			}
			if sum != n || merged != (w >= 2) {
				t.Fatalf("n=%d w=%d sizes=%v merged=%v", n, w, sizes, merged)
			}
		}
	}
}
