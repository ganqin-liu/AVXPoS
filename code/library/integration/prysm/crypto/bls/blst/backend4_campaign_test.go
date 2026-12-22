//go:build linux && amd64 && !blst_disabled && !bazel && opttest

package blst

// Validation campaign of the batch verification path: differential and
// lifecycle tests. run_validation.sh runs them in a copy of the integration tree.
//
//   TestCampaignVMSMatrix   differential VerifyMultipleSignatures (VMS) vs BLST
//                           with FIXED coefficients over batch size x worker
//                           count x invalid position x invalid kind, checking
//                           identical verdicts, native context lifecycle
//                           (allocated == freed), early/late rejection
//                           observability, merge counts, the ranges actually
//                           formed, and acceptance of the next valid batch on
//                           the same backend state after a rejection.
//   TestCampaignInactiveLanes  batches whose last native range has 1..7 active
//                           lanes (base + t, t = 1..7) for one and several
//                           worker ranges, same checks.
//
// The merge-tree / native width shapes are derived from the plan code
// (avxbridge.MAVBatchPlanForTesting, bridge.go mergeCommittedPairingCtxsTree,
// src/generated/vms8_aggregate.h chunking, src/pairing_r52_schedule.c) and
// cross-checked against the native trace histogram (bridge4.c slots 15/16+n).

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"os"
	"sort"
	"strconv"
	"testing"
	"unsafe"

	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst/avxbridge"
)

// On-curve G2 point outside the prime-order subgroup (same fixture as
// TestOptDifferentialLateReject).
const campaignNonGroupHex = "acb0124c7574f281a293f4185cad3cb22681d520917ce46665243eacb051000d8bacf75e1451870ca6b3b9e6c9d41a7b02ead2685a84188a4fafd3825daf6a989625d719ccd2d83a40101f4a453fca62878c890eca622363f9ddb8f367a91e84"

var campaignSizes = []int{1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 15, 16, 17, 24, 31, 32, 33, 64, 100, 128, 255, 256, 257, 512, 1000}
var campaignWorkers = []int{1, 2, 3, 4, 8, 16, 32}
var campaignKinds = []string{"wrong_message", "wrong_signature", "non_subgroup", "infinity"}

// Kinds rejected inside the native accumulate (before any Miller/commit):
// subgroup failure (BLST_POINT_NOT_IN_GROUP). wrong_message / wrong_signature
// are only detected by the final pairing equation (late rejection).
func campaignEarly(kind string) bool { return kind == "non_subgroup" || kind == "infinity" }

type campaignShape struct {
	N             int      `json:"n"`
	Workers       int      `json:"workers_requested"`
	ChosenWorkers int      `json:"workers_chosen"`
	MultiCtx      bool     `json:"multi_context_path"`
	Ranges        []int    `json:"range_sizes"`
	TreeLevels    []int    `json:"tree_merges_per_level"`
	ExpectMerges  int      `json:"expected_native_merges"`
	ExpectCommits int      `json:"expected_native_commits"`
	LastTail      int      `json:"last_range_active_lanes_mod8"`
	Frontend      []string `json:"frontend_groups_per_range"`
	Miller        []string `json:"miller_grouping_per_64_chunk"`
}

type campaignStats struct {
	Cases        int             `json:"cases"`
	Passed       int             `json:"passed"`
	Failed       int             `json:"failed"`
	Retries      int             `json:"post_rejection_retries"`
	RetriesOK    int             `json:"post_rejection_retries_accepted"`
	BLSTAPI      int             `json:"blst_backend_public_api_comparisons"`
	Oracle       int             `json:"fixed_coefficient_oracle_comparisons"`
	ByKind       map[string]int  `json:"cases_by_kind"`
	ByWorkers    map[string]int  `json:"cases_by_workers"`
	Early        int             `json:"early_rejections_observed"`
	Late         int             `json:"late_rejections_observed"`
	Failures     []string        `json:"failures"`
	TailsCovered map[string]int  `json:"last_range_tails_covered"`
	Shapes       []campaignShape `json:"shapes"`
}

func newCampaignStats() *campaignStats {
	return &campaignStats{ByKind: map[string]int{}, ByWorkers: map[string]int{}, TailsCovered: map[string]int{}}
}

func (s *campaignStats) fail(t *testing.T, format string, args ...any) {
	t.Helper()
	msg := fmt.Sprintf(format, args...)
	s.Failed++
	if len(s.Failures) < 200 {
		s.Failures = append(s.Failures, msg)
	}
	t.Error(msg)
}

func (s *campaignStats) write(t *testing.T, name string) {
	t.Helper()
	t.Logf("CAMPAIGN %s: cases=%d passed=%d failed=%d retries=%d retries_ok=%d oracle=%d blst_api=%d early=%d late=%d",
		name, s.Cases, s.Passed, s.Failed, s.Retries, s.RetriesOK, s.Oracle, s.BLSTAPI, s.Early, s.Late)
	if dir := os.Getenv("CAMPAIGN_OUT"); dir != "" {
		data, err := json.MarshalIndent(s, "", " ")
		if err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(dir+"/"+name+".json", data, 0o644); err != nil {
			t.Fatal(err)
		}
	}
}

// millerGrouping mirrors src/pairing_r52_schedule.c r52_miller_scheduled for a
// block of m finite terms (m <= 64).
func millerGrouping(m int) string {
	switch {
	case m <= 3:
		return fmt.Sprintf("narrow%d", m)
	case m == 5 || m == 9 || m == 13:
		return fmt.Sprintf("w4x%d+narrow1", (m-1)/4)
	case m == 6:
		return "w2x3"
	case m < 14:
		g := (m + 3) / 4
		return fmt.Sprintf("w4x%d pad%d", g, g*4-m)
	default:
		g := (m + 7) / 8
		return fmt.Sprintf("w8x%d pad%d", g, g*8-m)
	}
}

// campaignPlan derives the shapes the Go scheduler and native route form for
// (n, requested workers). Must be called with PRYSM_AVX_BATCH_WORKERS set.
func campaignPlan(n, workers int) campaignShape {
	chosen := workers
	if chosen > n {
		chosen = n
	}
	_, ranges := avxbridge.MAVBatchPlanForTesting(n)
	s := campaignShape{N: n, Workers: workers, ChosenWorkers: chosen, MultiCtx: chosen >= 2}
	for _, r := range ranges {
		size := r.End - r.Start
		s.Ranges = append(s.Ranges, size)
		full, tail := size/8, size%8
		s.Frontend = append(s.Frontend, fmt.Sprintf("8x%d+tail%d", full, tail))
		for off := 0; off < size; off += 64 {
			m := size - off
			if m > 64 {
				m = 64
			}
			s.Miller = append(s.Miller, millerGrouping(m))
		}
	}
	last := s.Ranges[len(s.Ranges)-1]
	s.LastTail = last % 8
	if s.LastTail == 0 {
		s.LastTail = 8
	}
	if s.MultiCtx {
		// bridge.go mergeCommittedPairingCtxsTree: pairwise levels, then one
		// merge of the tree root into the main context.
		k := len(ranges)
		for k > 1 {
			pairs := k / 2
			s.TreeLevels = append(s.TreeLevels, pairs)
			s.ExpectMerges += pairs
			k = (k + 1) / 2
		}
		s.ExpectMerges++
		s.ExpectCommits = 1 + len(ranges)
	}
	return s
}

func campaignPositions(n int, ranges []avxbridge.BatchPlanRange) []int {
	set := map[int]bool{0: true, n / 2: true, n - 1: true}
	for i, r := range ranges {
		set[r.Start] = true
		set[r.End-1] = true
		if i == 0 || i == len(ranges)-1 {
			// native 8-group and 64-chunk boundaries inside the first and last range
			for _, p := range []int{r.Start + 7, r.Start + 8, r.Start + 63, r.Start + 64, r.End - 9, r.End - 8} {
				if p >= r.Start && p < r.End {
					set[p] = true
				}
			}
		}
	}
	out := make([]int, 0, len(set))
	for p := range set {
		out = append(out, p)
	}
	sort.Ints(out)
	return out
}

type campaign struct {
	t        *testing.T
	f        backend4Fixture
	keys     []blstPublicKey
	coeff    []byte
	nonGroup []byte
	inf      []byte
	stats    *campaignStats
}

func newCampaign(t *testing.T, maxN int) *campaign {
	t.Helper()
	useBackend4ForTest(t)
	c := &campaign{t: t, f: makeBackend4Fixture(t, maxN), stats: newCampaignStats()}
	c.keys = make([]blstPublicKey, maxN)
	c.coeff = make([]byte, 8*maxN)
	for i := range c.keys {
		c.keys[i] = *c.f.keys[i].(*PublicKey).p
		binary.LittleEndian.PutUint64(c.coeff[i*8:], uint64(i+1))
	}
	var err error
	if c.nonGroup, err = hex.DecodeString(campaignNonGroupHex); err != nil {
		t.Fatal(err)
	}
	c.inf = make([]byte, 96)
	c.inf[0] = 0xc0
	return c
}

// corrupt returns the signature/message slices for a batch of n with the
// given invalid kind at position pos (kind "" = valid batch).
func (c *campaign) corrupt(n, pos int, kind string) ([][]byte, [][32]byte) {
	sigs := append([][]byte(nil), c.f.sigs[:n]...)
	msgs := append([][32]byte(nil), c.f.msgs[:n]...)
	switch kind {
	case "":
	case "wrong_message":
		msgs[pos][31] ^= 1
	case "wrong_signature":
		sigs[pos] = c.f.sigs[(pos+1)%len(c.f.sigs)]
	case "non_subgroup":
		sigs[pos] = c.nonGroup
	case "infinity":
		sigs[pos] = c.inf
	default:
		c.t.Fatalf("unknown kind %q", kind)
	}
	return sigs, msgs
}

func campaignTrace7eq8() (uint64, uint64) { return avxbridge.OptTrace(7), avxbridge.OptTrace(8) }

// run executes one matrix cell: fixed-coefficient native entry vs BLST oracle,
// public API on opt, optional public API on the blst backend, lifecycle and
// trace checks, and the post-rejection valid retry.
func (c *campaign) run(where string, shape campaignShape, n int, kind string, sigs [][]byte, msgs [][32]byte, checkBLSTAPI bool) {
	t := c.t
	s := c.stats
	s.Cases++
	s.ByKind[kindName(kind)]++
	s.ByWorkers[strconv.Itoa(shape.Workers)]++
	want := kind == ""
	failedBefore := s.Failed

	oracle := backend4FixedOracle(sigs, msgs, c.keys[:n], c.coeff[:8*n])
	s.Oracle++
	if oracle != want {
		s.fail(t, "%s: BLST fixed-coefficient oracle=%v expected=%v", where, oracle, want)
	}

	avxbridge.OptResetTrace()
	got := avxbridge.MultipleAggregateVerifyMinPkCompressedSigs4(bytes.Join(sigs, nil), unsafe.Pointer(&c.keys[0]), msgs, c.coeff[:8*n], dst)
	if got != oracle {
		s.fail(t, "%s: native fixed-coefficient verdict=%v oracle=%v", where, got, oracle)
	}
	if a, b := campaignTrace7eq8(); a == 0 || a != b {
		s.fail(t, "%s: native contexts allocated=%d freed=%d", where, a, b)
	}
	// Ranges actually formed (bridge4.c counts range size n at slot 16+n for
	// n<=65, else slot 15) must equal the plan.
	hist := map[int]uint64{}
	for _, size := range shape.Ranges {
		if size <= 65 {
			hist[16+size]++
		} else {
			hist[15]++
		}
	}
	for slot, cnt := range hist {
		if avxbridge.OptTrace(slot) != cnt {
			s.fail(t, "%s: range histogram slot %d got %d want %d (plan %v)", where, slot, avxbridge.OptTrace(slot), cnt, shape.Ranges)
		}
	}
	if avxbridge.OptTrace(3) != uint64(len(shape.Ranges)) || avxbridge.OptTrace(6) != uint64(n) {
		s.fail(t, "%s: accumulate calls=%d items=%d want %d/%d", where, avxbridge.OptTrace(3), avxbridge.OptTrace(6), len(shape.Ranges), n)
	}
	merges, commits, finals, rejects := avxbridge.OptTrace(9), avxbridge.OptTrace(4), avxbridge.OptTrace(5), avxbridge.OptTrace(10)
	if kind != "" && campaignEarly(kind) {
		// Early rejection: the failing range's context is discarded; nothing is
		// merged or finalized.
		if rejects == 0 || merges != 0 || finals != 0 {
			s.fail(t, "%s: early rejection expected (rejects=%d merges=%d finals=%d)", where, rejects, merges, finals)
		} else {
			s.Early++
		}
	} else {
		if rejects != 0 || finals != 1 || merges != uint64(shape.ExpectMerges) || commits != uint64(shape.ExpectCommits) {
			s.fail(t, "%s: late path expected merges=%d commits=%d finals=1 rejects=0, got %d/%d/%d/%d", where, shape.ExpectMerges, shape.ExpectCommits, merges, commits, finals, rejects)
		} else if kind != "" {
			s.Late++
		}
	}

	avxbridge.OptResetTrace()
	if api, err := VerifyMultipleSignatures(sigs, msgs, c.f.keys[:n]); err != nil || api != oracle {
		s.fail(t, "%s: public API opt=%v err=%v oracle=%v", where, api, err, oracle)
	}
	if a, b := campaignTrace7eq8(); a == 0 || a != b {
		s.fail(t, "%s: public API contexts allocated=%d freed=%d", where, a, b)
	}
	if checkBLSTAPI {
		var blstAPI bool
		var blstErr error
		runOnBackend(t, backendBLST, func() { blstAPI, blstErr = VerifyMultipleSignatures(sigs, msgs, c.f.keys[:n]) })
		s.BLSTAPI++
		if blstErr != nil || blstAPI != oracle {
			s.fail(t, "%s: public API blst backend=%v err=%v oracle=%v", where, blstAPI, blstErr, oracle)
		}
	}
	if !want {
		// Late-rejection disposal: the next valid batch on the same backend
		// state (same pools, same worker policy) must be accepted and leak nothing.
		s.Retries++
		avxbridge.OptResetTrace()
		ok, err := VerifyMultipleSignatures(c.f.sigs[:n], c.f.msgs[:n], c.f.keys[:n])
		a, b := campaignTrace7eq8()
		if err != nil || !ok || a == 0 || a != b {
			s.fail(t, "%s: valid batch after rejection ok=%v err=%v allocated=%d freed=%d", where, ok, err, a, b)
		} else {
			s.RetriesOK++
		}
	}
	if s.Failed == failedBefore {
		s.Passed++
	}
}

func kindName(kind string) string {
	if kind == "" {
		return "valid"
	}
	return kind
}

func TestCampaignVMSMatrix(t *testing.T) {
	sizes, workers := campaignSizes, campaignWorkers
	if os.Getenv("CAMPAIGN_QUICK") == "1" {
		sizes, workers = []int{1, 5, 9, 17, 100}, []int{1, 3, 8}
	}
	maxN := sizes[len(sizes)-1]
	c := newCampaign(t, maxN)
	for _, w := range workers {
		t.Setenv("PRYSM_AVX_BATCH_WORKERS", strconv.Itoa(w))
		for _, n := range sizes {
			shape := campaignPlan(n, w)
			c.stats.Shapes = append(c.stats.Shapes, shape)
			c.stats.TailsCovered[strconv.Itoa(shape.LastTail)]++
			_, ranges := avxbridge.MAVBatchPlanForTesting(n)
			where := fmt.Sprintf("w=%d n=%d valid", w, n)
			sigs, msgs := c.corrupt(n, 0, "")
			c.run(where, shape, n, "", sigs, msgs, true)
			for _, pos := range campaignPositions(n, ranges) {
				canonical := pos == 0 || pos == n/2 || pos == n-1
				for _, kind := range campaignKinds {
					where := fmt.Sprintf("w=%d n=%d pos=%d %s", w, n, pos, kind)
					sigs, msgs := c.corrupt(n, pos, kind)
					c.run(where, shape, n, kind, sigs, msgs, canonical)
				}
			}
		}
	}
	c.stats.write(t, "campaign-matrix")
}

func TestCampaignInactiveLanes(t *testing.T) {
	type cfg struct{ workers, base int }
	cfgs := []cfg{{1, 0}, {1, 8}, {1, 64}, {2, 8}, {3, 24}}
	if os.Getenv("CAMPAIGN_QUICK") == "1" {
		cfgs = []cfg{{1, 0}, {3, 24}}
	}
	c := newCampaign(t, 128)
	for _, cf := range cfgs {
		t.Setenv("PRYSM_AVX_BATCH_WORKERS", strconv.Itoa(cf.workers))
		for tail := 1; tail <= 7; tail++ {
			n := cf.base + tail
			shape := campaignPlan(n, cf.workers)
			c.stats.Shapes = append(c.stats.Shapes, shape)
			c.stats.TailsCovered[strconv.Itoa(shape.LastTail)]++
			if shape.LastTail != tail {
				t.Fatalf("w=%d n=%d: last range tail %d, want %d (ranges %v)", cf.workers, n, shape.LastTail, tail, shape.Ranges)
			}
			_, ranges := avxbridge.MAVBatchPlanForTesting(n)
			last := ranges[len(ranges)-1]
			firstOfTailGroup := last.End - tail
			where := fmt.Sprintf("w=%d n=%d tail=%d valid", cf.workers, n, tail)
			sigs, msgs := c.corrupt(n, 0, "")
			c.run(where, shape, n, "", sigs, msgs, true)
			for _, pos := range []int{firstOfTailGroup, n - 1} {
				for _, kind := range campaignKinds {
					where := fmt.Sprintf("w=%d n=%d tail=%d pos=%d %s", cf.workers, n, tail, pos, kind)
					sigs, msgs := c.corrupt(n, pos, kind)
					c.run(where, shape, n, kind, sigs, msgs, true)
				}
			}
		}
	}
	c.stats.write(t, "campaign-inactive-lanes")
}
