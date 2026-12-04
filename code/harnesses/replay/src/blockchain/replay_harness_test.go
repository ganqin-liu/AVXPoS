package blockchain

// Fixed-input node-level replay harness.
//
// It imports a fixed sequence of real mainnet blocks through the real
// blockchain.Service.ReceiveBlock path (pre-state lookup, state transition with
// BLS verification by the backend selected through PRYSM_BLS_BACKEND, mocked
// execution engine, mocked data-availability check, fork-choice insertion and
// head computation, head/DB updates, checkpoint updates) and records per-block
// wall-clock timings of every stage.
//
// Per block the harness first performs the gossip-time validation that a real
// node runs before ReceiveBlock (verifying state selection, proposer signature,
// proposer index: beacon-chain/sync/validate_beacon_blocks.go validatePhase0Block)
// and then calls ReceiveBlock; both are timed.
//
// Inputs (REPLAY_INPUT_DIR, produced by cmd/replay-extract):
//   manifest.json, origin-state.ssz, origin-block.ssz, blocks/*.ssz
// Environment:
//   REPLAY_INPUT_DIR   input directory (required; the test is skipped otherwise)
//   REPLAY_OUT         per-block JSONL output path (default: $REPLAY_INPUT_DIR/../replay-out.jsonl)
//   REPLAY_REPS        repetitions, each with a fresh DB/service/fork choice (default 1)
//   REPLAY_WARMUP      blocks imported first through ReceiveBlockBatch, the
//                      initial-sync path a checkpoint-synced node uses before it
//                      switches to per-block gossip import (default 32 = one epoch;
//                      not timed per block)
//   REPLAY_N           number of blocks replayed through the gossip path after the
//                      warm-up (default: all remaining blocks in the manifest)
//   REPLAY_TAMPER      block index at which two corrupted copies are submitted before
//                      the genuine block: (a) corrupted proposer signature (must be
//                      rejected by the gossip-time signature check) and (b) corrupted
//                      first attestation signature with the block re-signed root
//                      unchanged by the proposer, i.e. a malicious proposer (must be
//                      rejected inside ReceiveBlock by batch verification); -1 disables
//   REPLAY_WORKDIR     directory for the per-repetition databases (default: temp dir)
//   REPLAY_LOG         logrus output file (default: discard; Info level when set)
//   REPLAY_KEEP_DB     "1" keeps the per-repetition databases
//   REPLAY_IDLE_MS     extra sleep after each accepted block (default 0)
//
// Between blocks a live node is idle for most of the 12 s slot while the
// post-block background work finishes (next-slot state cache, epoch-boundary
// committee/proposer caches). The harness reproduces that by waiting, outside
// the timed window, until the next-slot cache holds the new head (computing it
// synchronously if the import path did not, e.g. after the batch warm-up) and
// by running the epoch-boundary cache update synchronously (idle_wait_ns).
//
// Clock (v4): before every block the wall clock is shifted so that "now" is
// replayIntoSlot (2 s) into the block's own slot, i.e. the block is a timely
// block of the current slot exactly as a live node sees it. Nothing in the
// state transition reads the wall clock, but the post-block path does:
// getFCUArgsEarlyBlock sets proposingSlot = CurrentSlot()+1 and
// getPayloadAttribute processes a copy of the 2.35 M-validator post-state
// forward to that slot whenever it lies more than one epoch ahead of the state
// (the "no tracked proposer" early-out is only taken within the state's epoch
// or the next one). With the v1-v3 clock (now = one slot after the LAST block)
// that cost 2-5 s per block (fcu_get_args) for every block more than one epoch
// before the end of the window and vanished for the last 32 blocks; a live
// node never pays it. The same shift keeps the epochs-since-finality
// heuristics (hot-state-to-DB saving, committee cache sizing) in the live
// regime and makes fork choice treat the block as timely (proposer boost).
//
// Slot tick (v5): a live node runs fork choice's on_tick (Service.NewSlot:
// reset the proposer boost, at epoch starts pull up unrealized checkpoints and
// prune) at the start of every slot from the attestation routine, which the
// harness does not start. v4 therefore left the first measured block's
// proposer boost in place until the node was pruned at finalization, after
// which every head computation logged "invalid proposer boost root" (head
// unaffected: single chain). v5 calls NewSlot(slot) before each block, i.e.
// the tick at the start of the block's slot.
//
// Run:  PRYSM_BLS_BACKEND=blst|opt [PRYSM_BLS_TRACE_FILE=...] \
//       prysm-blockchain-replay.test -test.run '^TestReplayHarness$' -test.v -test.count=1

import (
	"context"
	"encoding/json"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"runtime"
	"strconv"
	"sync"
	"testing"
	"time"

	mock "github.com/OffchainLabs/prysm/v7/beacon-chain/blockchain/testing"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/cache"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/cache/depositsnapshot"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/blocks"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/helpers"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/transition"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/das"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/db/filesystem"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/db/kv"
	mockExecution "github.com/OffchainLabs/prysm/v7/beacon-chain/execution/testing"
	doublylinkedtree "github.com/OffchainLabs/prysm/v7/beacon-chain/forkchoice/doubly-linked-tree"
	lightclient "github.com/OffchainLabs/prysm/v7/beacon-chain/light-client"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/operations/attestations"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/operations/blstoexec"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/operations/slashings"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/operations/voluntaryexits"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/startup"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/state"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/state/stategen"
	"github.com/OffchainLabs/prysm/v7/config/features"
	"github.com/OffchainLabs/prysm/v7/config/params"
	consensusblocks "github.com/OffchainLabs/prysm/v7/consensus-types/blocks"
	"github.com/OffchainLabs/prysm/v7/consensus-types/interfaces"
	"github.com/OffchainLabs/prysm/v7/consensus-types/primitives"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst"
	blstrace "github.com/OffchainLabs/prysm/v7/crypto/bls/trace"
	"github.com/OffchainLabs/prysm/v7/encoding/ssz/detect"
	"github.com/OffchainLabs/prysm/v7/genesis"
	"github.com/OffchainLabs/prysm/v7/testing/require"
	"github.com/OffchainLabs/prysm/v7/time/slots"
	dto "github.com/prometheus/client_model/go"
	"github.com/sirupsen/logrus"
)

type replayManifest struct {
	Origin struct {
		Slot        uint64 `json:"slot"`
		Root        string `json:"root"`
		ForkVersion string `json:"fork_version"`
		StateFile   string `json:"state_file"`
		BlockFile   string `json:"block_file"`
		Validators  int    `json:"validators"`
	} `json:"origin"`
	Blocks []replayManifestBlock `json:"blocks"`
}

type replayManifestBlock struct {
	Index        int    `json:"index"`
	Slot         uint64 `json:"slot"`
	Root         string `json:"root"`
	File         string `json:"file"`
	Blinded      bool   `json:"blinded"`
	Attestations int    `json:"attestations"`
	SyncBits     int    `json:"sync_committee_bits"`
	Blobs        int    `json:"blob_kzg_commitments"`
	Transactions int    `json:"transactions"`
}

type replayRecord struct {
	Kind            string           `json:"kind"`
	Backend         string           `json:"backend"`
	BackendRequest  string           `json:"backend_requested"`
	TraceEnabled    bool             `json:"trace_enabled"`
	GoMaxProcs      int              `json:"gomaxprocs"`
	NumCPU          int              `json:"num_cpu"`
	Rep             int              `json:"rep"`
	Index           int              `json:"index"`
	Slot            uint64           `json:"slot"`
	Epoch           uint64           `json:"epoch"`
	EpochBoundary   bool             `json:"epoch_boundary"`
	Root            string           `json:"root"`
	Tampered        bool             `json:"tampered"`
	TamperMode      string           `json:"tamper_mode,omitempty"`
	Accepted        bool             `json:"accepted"`
	Error           string           `json:"error,omitempty"`
	StartUnixNS     int64            `json:"start_unix_ns"`
	EndUnixNS       int64            `json:"end_unix_ns"`
	TotalNS         int64            `json:"total_ns"`
	GossipNS        int64            `json:"gossip_ns"`
	ReceiveNS       int64            `json:"receive_block_ns"`
	IdleWaitNS      int64            `json:"idle_wait_ns"`
	RejectedAt      string           `json:"rejected_at,omitempty"`
	Stages          map[string]int64 `json:"stages_ns"`
	StageCalls      map[string]int   `json:"stage_calls"`
	ExpectedState   string           `json:"expected_state_root"`
	PostStateRoot   string           `json:"post_state_root,omitempty"`
	PostStateMatch  bool             `json:"post_state_match"`
	HeadRoot        string           `json:"head_root"`
	HeadSlot        uint64           `json:"head_slot"`
	JustifiedEpoch  uint64           `json:"fc_justified_epoch"`
	FinalizedEpoch  uint64           `json:"fc_finalized_epoch"`
	JustifiedMoved  bool             `json:"justified_moved"`
	FinalizedMoved  bool             `json:"finalized_moved"`
	Attestations    int              `json:"attestations"`
	SyncBits        int              `json:"sync_committee_bits"`
	Blobs           int              `json:"blob_kzg_commitments"`
	Transactions    int              `json:"transactions"`
	MetricSTMs      float64          `json:"metric_state_transition_ms"`
	MetricOnBlockMs float64          `json:"metric_on_block_ms"`
	MetricChainMs   float64          `json:"metric_chain_service_ms"`
}

type replaySummary struct {
	Kind              string `json:"kind"`
	Backend           string `json:"backend"`
	Rep               int    `json:"rep"`
	Blocks            int    `json:"blocks"`
	Warmup            int    `json:"warmup_blocks"`
	WarmupNS          int64  `json:"warmup_ns"`
	Accepted          int    `json:"accepted"`
	Rejected          int    `json:"rejected"`
	TamperRejected    bool   `json:"tamper_rejected"`
	TamperError       string `json:"tamper_error,omitempty"`
	TamperAttRejected bool   `json:"tamper_attestation_rejected"`
	TamperAttError    string `json:"tamper_attestation_error,omitempty"`
	HeadRoot          string `json:"head_root"`
	HeadSlot          uint64 `json:"head_slot"`
	HeadStateRoot     string `json:"head_state_root"`
	FinalizedEpoch    uint64 `json:"fc_finalized_epoch"`
	JustifiedEpoch    uint64 `json:"fc_justified_epoch"`
	SetupNS           int64  `json:"setup_ns"`
	ReplayNS          int64  `json:"replay_ns"`
	OriginSlot        uint64 `json:"origin_slot"`
	OriginRoot        string `json:"origin_root"`
	Validators        int    `json:"validators"`
	Hostname          string `json:"hostname"`
	GoVersion         string `json:"go_version"`
}

type stageCollector struct {
	mu    sync.Mutex
	ns    map[string]int64
	calls map[string]int
}

func (c *stageCollector) reset() {
	c.mu.Lock()
	c.ns = map[string]int64{}
	c.calls = map[string]int{}
	c.mu.Unlock()
}

func (c *stageCollector) observe(stage string, d time.Duration) {
	c.mu.Lock()
	c.ns[stage] += d.Nanoseconds()
	c.calls[stage]++
	c.mu.Unlock()
}

func (c *stageCollector) snapshot() (map[string]int64, map[string]int) {
	c.mu.Lock()
	defer c.mu.Unlock()
	ns := make(map[string]int64, len(c.ns))
	for k, v := range c.ns {
		ns[k] = v
	}
	calls := make(map[string]int, len(c.calls))
	for k, v := range c.calls {
		calls[k] = v
	}
	return ns, calls
}

func summarySum(w interface{ Write(*dto.Metric) error }) float64 {
	m := &dto.Metric{}
	if err := w.Write(m); err != nil || m.GetSummary() == nil {
		return 0
	}
	return m.GetSummary().GetSampleSum()
}

func envInt(name string, def int) int {
	if v := os.Getenv(name); v != "" {
		n, err := strconv.Atoi(v)
		if err == nil {
			return n
		}
	}
	return def
}

type replayBlock struct {
	block interfaces.ReadOnlySignedBeaconBlock
	root  [32]byte
	meta  int // index into manifest
}

func TestReplayHarness(t *testing.T) {
	inputDir := os.Getenv("REPLAY_INPUT_DIR")
	if inputDir == "" {
		t.Skip("REPLAY_INPUT_DIR not set")
	}
	outPath := os.Getenv("REPLAY_OUT")
	if outPath == "" {
		outPath = filepath.Join(inputDir, "..", "replay-out.jsonl")
	}
	reps := envInt("REPLAY_REPS", 1)
	warmup := envInt("REPLAY_WARMUP", 32)
	n := envInt("REPLAY_N", 0)
	tamperIdx := envInt("REPLAY_TAMPER", -1)
	workDir := os.Getenv("REPLAY_WORKDIR")
	if workDir == "" {
		workDir = t.TempDir()
	}
	keepDB := os.Getenv("REPLAY_KEEP_DB") == "1"
	idleMS := envInt("REPLAY_IDLE_MS", 0)
	if lp := os.Getenv("REPLAY_LOG"); lp != "" {
		f, err := os.OpenFile(lp, os.O_CREATE|os.O_WRONLY|os.O_APPEND, 0o644)
		require.NoError(t, err)
		logrus.SetOutput(f) // left open: background goroutines may still log at exit
		logrus.SetLevel(logrus.InfoLevel)
	} else {
		logrus.SetOutput(io.Discard)
	}
	// Mainnet is the active configuration unless a test overrides it; make it explicit.
	params.SetupTestConfigCleanup(t)
	params.OverrideBeaconConfig(params.MainnetConfig().Copy())
	// Production beacon-chain default (features.ConfigureBeaconChain): batch
	// verification failures fall back to per-signature verification.
	features.Init(&features.Flags{EnableVerboseSigVerification: true})

	mb, err := os.ReadFile(filepath.Join(inputDir, "manifest.json"))
	require.NoError(t, err)
	var man replayManifest
	require.NoError(t, json.Unmarshal(mb, &man))
	stateBytes, err := os.ReadFile(filepath.Join(inputDir, man.Origin.StateFile))
	require.NoError(t, err)
	originBlockBytes, err := os.ReadFile(filepath.Join(inputDir, man.Origin.BlockFile))
	require.NoError(t, err)
	if warmup < 0 || warmup >= len(man.Blocks) {
		t.Fatalf("REPLAY_WARMUP=%d out of range (manifest has %d blocks)", warmup, len(man.Blocks))
	}
	if n <= 0 || warmup+n > len(man.Blocks) {
		n = len(man.Blocks) - warmup
	}
	total := warmup + n
	cf, err := detect.FromState(stateBytes)
	require.NoError(t, err)
	blocks := make([]replayBlock, 0, total)
	for i := 0; i < total; i++ {
		e := man.Blocks[i]
		raw, err := os.ReadFile(filepath.Join(inputDir, e.File))
		require.NoError(t, err)
		var blk interfaces.SignedBeaconBlock
		if e.Blinded {
			blk, err = cf.UnmarshalBlindedBeaconBlock(raw)
		} else {
			blk, err = cf.UnmarshalBeaconBlock(raw)
		}
		require.NoError(t, err, "block %d", i)
		root, err := blk.Block().HashTreeRoot()
		require.NoError(t, err)
		require.Equal(t, e.Root, fmt.Sprintf("%#x", root), "manifest root mismatch at index %d", i)
		require.Equal(t, e.Slot, uint64(blk.Block().Slot()))
		blocks = append(blocks, replayBlock{block: blk, root: root, meta: i})
	}

	out, err := os.OpenFile(outPath, os.O_CREATE|os.O_WRONLY|os.O_APPEND, 0o644)
	require.NoError(t, err)
	defer out.Close()
	enc := json.NewEncoder(out)

	backend := blst.ActiveBackend()
	t.Logf("replay backend=%s requested=%s trace=%v gomaxprocs=%d warmup=%d blocks=%d reps=%d tamper=%d origin_slot=%d",
		backend, os.Getenv("PRYSM_BLS_BACKEND"), blstrace.Enabled(), runtime.GOMAXPROCS(0), warmup, n, reps, tamperIdx, man.Origin.Slot)

	for rep := 1; rep <= reps; rep++ {
		runReplayRep(t, rep, &man, stateBytes, originBlockBytes, blocks, warmup, tamperIdx, workDir, keepDB, idleMS, enc, backend)
	}
	// Let the asynchronous BLS tracer flush its buffer before the process exits.
	if blstrace.Enabled() {
		time.Sleep(2500 * time.Millisecond)
	}
}

func runReplayRep(t *testing.T, rep int, man *replayManifest, stateBytes, originBlockBytes []byte, blocks []replayBlock,
	warmup, tamperIdx int, workDir string, keepDB bool, idleMS int, enc *json.Encoder, backend string) {
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	setupStart := time.Now()
	dbDir := filepath.Join(workDir, fmt.Sprintf("rep-%d-%s", rep, backend))
	require.NoError(t, os.RemoveAll(dbDir))
	beaconDB, err := kv.NewKVStore(ctx, dbDir)
	require.NoError(t, err)
	// As beacon-chain/node does: embedded mainnet genesis into the fresh DB, then the checkpoint origin.
	require.NoError(t, genesis.Initialize(ctx, dbDir))
	require.NoError(t, beaconDB.EnsureEmbeddedGenesis(ctx))
	defer func() {
		require.NoError(t, beaconDB.Close())
		if !keepDB {
			_ = os.RemoveAll(dbDir)
		}
	}()
	// Checkpoint-sync style initialisation: exactly what beacon-chain/sync/checkpoint does.
	require.NoError(t, beaconDB.SaveOrigin(ctx, stateBytes, originBlockBytes))
	cf, err := detect.FromState(stateBytes)
	require.NoError(t, err)
	st, err := cf.UnmarshalBeaconState(stateBytes)
	require.NoError(t, err)

	fcs := doublylinkedtree.New()
	sg := stategen.New(beaconDB, fcs)
	fcs.SetBalancesByRooter(sg.ActiveNonSlashedBalancesByRoot)
	notif := &mockBeaconNode{}
	cs := startup.NewClockSynchronizer()
	attPool := attestations.NewPool()
	attSrv, err := attestations.NewService(ctx, &attestations.Config{Pool: attPool})
	require.NoError(t, err)
	dc, err := depositsnapshot.New()
	require.NoError(t, err)
	opts := []Option{
		WithDatabase(beaconDB),
		WithStateNotifier(notif),
		WithStateGen(sg),
		WithForkChoiceStore(fcs),
		WithClockSynchronizer(cs),
		WithAttestationPool(attPool),
		WithAttestationService(attSrv),
		WithExitPool(voluntaryexits.NewPool()),
		WithSlashingPool(slashings.NewPool()),
		WithBLSToExecPool(blstoexec.NewPool()),
		WithDepositCache(dc),
		WithPayloadIDCache(cache.NewPayloadIDCache()),
		WithTrackedValidatorsCache(cache.NewTrackedValidatorsCache()),
		WithBlobStorage(filesystem.NewEphemeralBlobStorage(t)),
		WithDataColumnStorage(filesystem.NewEphemeralDataColumnStorage(t)),
		WithSyncChecker(mock.MockChecker{}),
		WithExecutionEngineCaller(&mockExecution.EngineClient{}), // NewPayload/ForkchoiceUpdated return VALID immediately
		WithP2PBroadcaster(&mockAccessor{}),
		WithLightClientStore(&lightclient.Store{}),
		WithFinalizedStateAtStartUp(st),
	}
	s, err := NewService(ctx, opts...)
	require.NoError(t, err)
	require.NoError(t, s.StartFromSavedState(st))
	// Shift the wall clock so that "now" is replayIntoSlot into the slot of the
	// first block imported through the gossip path (the warm-up blocks are then
	// in the recent past, as for a node finishing initial sync); it is shifted
	// again before every measured block (see the file comment, "Clock (v4)").
	firstMeasured := warmup
	if firstMeasured >= len(blocks) {
		firstMeasured = len(blocks) - 1
	}
	setReplayClock(s, fcs, blocks[firstMeasured].block.Block().Slot(), replayIntoSlot)

	collector := &stageCollector{}
	replayStageObserver = collector.observe
	defer func() { replayStageObserver = nil }()
	// v3: the batch (initial-sync) import path checks Fulu data-column
	// availability against the node's column storage instead of the caller's
	// AvailabilityChecker and would wait forever here (no gossip, no column
	// fetching: the v2 128-block run stalled in areDataColumnsAvailable during
	// the warm-up). Route it through the same mocked checker ReceiveBlock uses.
	replayDataColumnCheck = func(ctx context.Context, avs das.AvailabilityChecker, b consensusblocks.ROBlock) error {
		if avs == nil {
			return nil
		}
		return avs.IsDataAvailable(ctx, s.CurrentSlot(), b)
	}
	defer func() { replayDataColumnCheck = nil }()

	hostname, _ := os.Hostname()
	setupNS := time.Since(setupStart).Nanoseconds()
	t.Logf("rep %d: service ready in %s (origin slot %d, head %#x)", rep, time.Duration(setupNS), man.Origin.Slot, s.headRoot())

	// Warm-up: initial-sync batch import (ReceiveBlockBatch), as after checkpoint sync.
	warmupNS := int64(0)
	if warmup > 0 {
		ro := make([]consensusblocks.ROBlock, 0, warmup)
		for _, rb := range blocks[:warmup] {
			r, err := consensusblocks.NewROBlockWithRoot(rb.block, rb.root)
			require.NoError(t, err)
			ro = append(ro, r)
		}
		wStart := time.Now()
		// Bounded so that a stall in the batch path fails the run instead of hanging it.
		wctx, wcancel := context.WithTimeout(ctx, 20*time.Minute)
		err = s.ReceiveBlockBatch(wctx, ro, &das.MockAvailabilityStore{})
		wcancel()
		require.NoError(t, err, "warm-up batch import")
		last := blocks[warmup-1]
		settleAfterBlock(ctx, s, last.block, last.root, 0)
		warmupNS = time.Since(wStart).Nanoseconds()
		t.Logf("rep %d: warm-up of %d blocks via ReceiveBlockBatch in %s, head slot %d", rep, warmup, time.Duration(warmupNS), s.headSlot())
	}
	measured := blocks[warmup:]
	accepted, rejected := 0, 0
	tamperRejected := false
	tamperErr := ""
	tamperAttRejected := false
	tamperAttErr := ""
	replayStart := time.Now()
	for i, rb := range measured {
		// v4: the block (and its tampered copies) arrive replayIntoSlot into their own slot.
		setReplayClock(s, fcs, rb.block.Block().Slot(), replayIntoSlot)
		// v5: the slot tick a live node ran at the start of this slot (not timed).
		require.NoError(t, s.NewSlot(ctx, rb.block.Block().Slot()), "new slot tick")
		if i == tamperIdx && i+warmup > 0 {
			prev := blocks[warmup+i-1].block
			// (a) well-formed but wrong proposer signature (the previous block's
			// signature), same root: must fail the gossip-time check after a full
			// signature verification.
			tampered, err := rb.block.Copy()
			require.NoError(t, err)
			psig := prev.Signature()
			tampered.SetSignature(psig[:])
			rec := replayOne(ctx, t, s, fcs, collector, tampered, rb.root, rep, i, "proposer", man, backend)
			tamperRejected = !rec.Accepted
			tamperErr = rec.Error
			require.NoError(t, enc.Encode(rec))
			if rec.Accepted {
				t.Errorf("proposer-tampered block %d was accepted", i)
			}
			// (b) malicious-proposer model: the first attestation carries a
			// well-formed but wrong signature (taken from the previous block's
			// first attestation), the block's state_root is recomputed so that it
			// is consistent with the corrupted body, and the proposer signature
			// check is skipped (the proposer signed the corrupted body). The block
			// must be rejected inside ReceiveBlock by batch signature verification.
			if len(rb.block.Block().Body().Attestations()) > 0 && len(prev.Block().Body().Attestations()) > 0 {
				tampered2, err := rb.block.Copy()
				require.NoError(t, err)
				atts := tampered2.Block().Body().Attestations()
				atts[0].SetSignature(prev.Block().Body().Attestations()[0].GetSignature())
				preState, err := s.cfg.StateGen.StateByRoot(ctx, rb.block.Block().ParentRoot())
				require.NoError(t, err)
				stRoot, err := transition.CalculateStateRoot(ctx, preState, tampered2)
				require.NoError(t, err)
				tampered2.SetStateRoot(stRoot[:])
				root2, err := tampered2.Block().HashTreeRoot()
				require.NoError(t, err)
				rec2 := replayOne(ctx, t, s, fcs, collector, tampered2, root2, rep, i, "attestation", man, backend)
				tamperAttRejected = !rec2.Accepted
				tamperAttErr = rec2.Error
				require.NoError(t, enc.Encode(rec2))
				if rec2.Accepted {
					t.Errorf("attestation-tampered block %d was accepted", i)
				}
			}
		}
		rec := replayOne(ctx, t, s, fcs, collector, rb.block, rb.root, rep, i, "", man, backend)
		if rec.Accepted {
			rec.IdleWaitNS = settleAfterBlock(ctx, s, rb.block, rb.root, 30*time.Second)
			if idleMS > 0 {
				time.Sleep(time.Duration(idleMS) * time.Millisecond)
			}
		}
		require.NoError(t, enc.Encode(rec))
		if rec.Accepted {
			accepted++
		} else {
			rejected++
			t.Errorf("block %d slot %d rejected: %s", i, rec.Slot, rec.Error)
		}
	}
	replayNS := time.Since(replayStart).Nanoseconds()
	headState, err := s.HeadState(ctx)
	require.NoError(t, err)
	hsr, err := headState.HashTreeRoot(ctx)
	require.NoError(t, err)
	sum := replaySummary{Kind: "rep_summary", Backend: backend, Rep: rep, Blocks: len(measured), Warmup: warmup, WarmupNS: warmupNS, Accepted: accepted, Rejected: rejected,
		TamperRejected: tamperRejected, TamperError: tamperErr, TamperAttRejected: tamperAttRejected, TamperAttError: tamperAttErr, HeadRoot: fmt.Sprintf("%#x", s.headRoot()), HeadSlot: uint64(s.headSlot()),
		HeadStateRoot: fmt.Sprintf("%#x", hsr), FinalizedEpoch: uint64(fcs.FinalizedCheckpoint().Epoch), JustifiedEpoch: uint64(fcs.JustifiedCheckpoint().Epoch),
		SetupNS: setupNS, ReplayNS: replayNS, OriginSlot: man.Origin.Slot, OriginRoot: man.Origin.Root, Validators: man.Origin.Validators,
		Hostname: hostname, GoVersion: runtime.Version()}
	require.NoError(t, enc.Encode(sum))
	t.Logf("rep %d: %d accepted, %d rejected, tamper_rejected=%v head slot %d root %#x state %#x replay %s",
		rep, accepted, rejected, tamperRejected, s.headSlot(), s.headRoot(), hsr, time.Duration(replayNS))
}

func replayOne(ctx context.Context, t *testing.T, s *Service, fcs *doublylinkedtree.ForkChoice, collector *stageCollector,
	blk interfaces.ReadOnlySignedBeaconBlock, root [32]byte, rep, idx int, tamperMode string, man *replayManifest, backend string) *replayRecord {
	tampered := tamperMode != ""
	var meta *replayManifestBlock
	for i := range man.Blocks {
		if man.Blocks[i].Slot == uint64(blk.Block().Slot()) {
			meta = &man.Blocks[i]
			break
		}
	}
	if meta == nil {
		t.Fatalf("slot %d not in manifest", blk.Block().Slot())
	}
	rec := &replayRecord{Kind: "block", Backend: backend, BackendRequest: os.Getenv("PRYSM_BLS_BACKEND"), TraceEnabled: blstrace.Enabled(),
		GoMaxProcs: runtime.GOMAXPROCS(0), NumCPU: runtime.NumCPU(), Rep: rep, Index: idx, Slot: meta.Slot,
		Epoch: uint64(slots.ToEpoch(primitives.Slot(meta.Slot))), EpochBoundary: meta.Slot%uint64(params.BeaconConfig().SlotsPerEpoch) == 0,
		Root: fmt.Sprintf("%#x", root), Tampered: tampered, TamperMode: tamperMode, ExpectedState: fmt.Sprintf("%#x", blk.Block().StateRoot()),
		Attestations: meta.Attestations, SyncBits: meta.SyncBits, Blobs: meta.Blobs, Transactions: meta.Transactions}
	jBefore := fcs.JustifiedCheckpoint().Epoch
	fBefore := fcs.FinalizedCheckpoint().Epoch
	stBefore := summarySum(stateTransitionProcessingTime)
	obBefore := summarySum(onBlockProcessingTime)
	csBefore := summarySum(chainServiceProcessingTime)
	collector.reset()

	start := time.Now()
	rec.StartUnixNS = start.UnixNano()
	var err error
	if tamperMode == "attestation" {
		// malicious-proposer model: the proposer signature over the corrupted body is assumed valid
		err = nil
	} else {
		err = gossipValidate(ctx, s, blk, root)
	}
	afterGossip := time.Now()
	rec.GossipNS = afterGossip.Sub(start).Nanoseconds()
	if err != nil {
		rec.RejectedAt = "gossip_proposer_signature"
	} else {
		err = s.ReceiveBlock(ctx, blk, root, &das.MockAvailabilityStore{})
		if err != nil {
			rec.RejectedAt = "receive_block"
		}
	}
	end := time.Now()
	rec.EndUnixNS = end.UnixNano()
	rec.ReceiveNS = end.Sub(afterGossip).Nanoseconds()
	rec.TotalNS = end.Sub(start).Nanoseconds()
	rec.Stages, rec.StageCalls = collector.snapshot()
	rec.Stages["gossip_proposer_signature"] = rec.GossipNS
	rec.Accepted = err == nil
	if err != nil {
		rec.Error = err.Error()
	}
	rec.MetricSTMs = summarySum(stateTransitionProcessingTime) - stBefore
	rec.MetricOnBlockMs = summarySum(onBlockProcessingTime) - obBefore
	rec.MetricChainMs = summarySum(chainServiceProcessingTime) - csBefore
	rec.HeadRoot = fmt.Sprintf("%#x", s.headRoot())
	rec.HeadSlot = uint64(s.headSlot())
	rec.JustifiedEpoch = uint64(fcs.JustifiedCheckpoint().Epoch)
	rec.FinalizedEpoch = uint64(fcs.FinalizedCheckpoint().Epoch)
	rec.JustifiedMoved = fcs.JustifiedCheckpoint().Epoch != jBefore
	rec.FinalizedMoved = fcs.FinalizedCheckpoint().Epoch != fBefore
	if err == nil {
		if ps := s.cfg.StateGen.StateByRootIfCachedNoCopy(root); ps != nil && !ps.IsNil() {
			r, herr := ps.HashTreeRoot(ctx)
			if herr == nil {
				rec.PostStateRoot = fmt.Sprintf("%#x", r)
				rec.PostStateMatch = r == blk.Block().StateRoot()
			}
		}
	}
	return rec
}

// gossipValidate mirrors the signature-related part of the gossip validator
// (beacon-chain/sync/validate_beacon_blocks.go validatePhase0Block /
// blockVerifyingState): parent must be in fork choice; the verifying state is
// the head state (same epoch) or the parent state advanced to the block's
// slot; proposer signature and proposer index are checked.
func gossipValidate(ctx context.Context, s *Service, blk interfaces.ReadOnlySignedBeaconBlock, root [32]byte) error {
	parentRoot := blk.Block().ParentRoot()
	if !s.InForkchoice(parentRoot) {
		return ErrNotDescendantOfFinalized
	}
	headRoot := s.headRoot()
	blockEpoch := slots.ToEpoch(blk.Block().Slot())
	headEpoch := slots.ToEpoch(s.headSlot())
	var verifying state.ReadOnlyBeaconState
	var err error
	if parentRoot == headRoot && blockEpoch == headEpoch {
		verifying, err = s.HeadStateReadOnly(ctx)
	} else if parentRoot == headRoot {
		hs, herr := s.HeadState(ctx)
		if herr != nil {
			return herr
		}
		verifying, err = transition.ProcessSlotsForBlock(ctx, hs, blk.Block())
	} else {
		roblock, rerr := consensusblocks.NewROBlockWithRoot(blk, root)
		if rerr != nil {
			return rerr
		}
		ps, perr := s.GetBlockPreState(ctx, roblock)
		if perr != nil {
			return perr
		}
		if slots.ToEpoch(ps.Slot()) == blockEpoch {
			verifying = ps
		} else {
			verifying, err = transition.ProcessSlotsForBlock(ctx, ps, blk.Block())
		}
	}
	if err != nil {
		return err
	}
	if err := blocks.VerifyBlockSignatureUsingCurrentFork(verifying, blk, root); err != nil {
		return err
	}
	idx, err := helpers.BeaconProposerIndexAtSlot(ctx, verifying, blk.Block().Slot())
	if err != nil {
		return err
	}
	if blk.Block().ProposerIndex() != idx {
		return fmt.Errorf("incorrect proposer index")
	}
	return nil
}

// replayIntoSlot is how far into its own slot a replayed block "arrives"
// (a timely block; the attestation deadline is 4 s).
const replayIntoSlot = 2 * time.Second

// setReplayClock shifts the service's and fork choice's genesis time so that
// the wall clock is `into` after the start of `slot`.
func setReplayClock(s *Service, fcs *doublylinkedtree.ForkChoice, slot primitives.Slot, into time.Duration) {
	genesis := time.Now().Add(-(time.Duration(uint64(slot))*time.Duration(params.BeaconConfig().SecondsPerSlot)*time.Second + into))
	s.genesisTime = genesis
	fcs.SetGenesisTime(genesis)
}

// settleAfterBlock waits for the asynchronous post-block cache work that a live
// node completes during the idle part of the slot: the next-slot state cache
// (updateCachesPostBlockProcessing goroutine) and, at epoch ends, the
// epoch-boundary caches (idempotent; run synchronously here). If the next-slot
// cache does not hold the block within `wait` (the batch import path never
// fills it; a live node fills it in lateBlockTasks), it is computed
// synchronously from the cached post-state.
func settleAfterBlock(ctx context.Context, s *Service, blk interfaces.ReadOnlySignedBeaconBlock, root [32]byte, wait time.Duration) int64 {
	start := time.Now()
	slot := blk.Block().Slot()
	deadline := start.Add(wait)
	for transition.NextSlotState(root[:], slot+1) == nil && time.Now().Before(deadline) {
		time.Sleep(2 * time.Millisecond)
	}
	if transition.NextSlotState(root[:], slot+1) == nil {
		if st := s.cfg.StateGen.StateByRootIfCachedNoCopy(root); st != nil && !st.IsNil() {
			if err := transition.UpdateNextSlotCache(ctx, root[:], st); err != nil {
				logrus.WithError(err).Warn("replay: next-slot cache update failed")
			}
		}
	}
	if slots.IsEpochEnd(slot) {
		if st := s.cfg.StateGen.StateByRootIfCachedNoCopy(root); st != nil && !st.IsNil() {
			if err := s.handleEpochBoundary(ctx, slot, st, root[:]); err != nil {
				logrus.WithError(err).Warn("replay: epoch boundary cache update failed")
			}
		}
	}
	return time.Since(start).Nanoseconds()
}
