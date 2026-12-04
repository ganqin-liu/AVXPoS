package blockchain

import (
	"context"
	"time"

	"github.com/OffchainLabs/prysm/v7/beacon-chain/das"
	consensusblocks "github.com/OffchainLabs/prysm/v7/consensus-types/blocks"
)

// replayStageObserver, when non-nil, receives the wall-clock duration of the
// named stages inside ReceiveBlock (state transition, execution-engine call,
// data-availability check, fork-choice insertion/attestations/head, post-state
// save, checkpoint update). It is nil in production and is only set by the
// fixed-input replay harness (replay_harness_test.go); the only cost on the
// normal path is a nil check per stage. Stages may be observed concurrently
// (validateExecutionAndConsensus runs the state transition and the engine
// call in parallel goroutines), so the observer must be safe for concurrent use.
var replayStageObserver func(stage string, d time.Duration)

func replayObserve(stage string, start time.Time) {
	if f := replayStageObserver; f != nil {
		f(stage, time.Since(start))
	}
}

// replayDataColumnCheck, when non-nil, replaces the Fulu data-column
// availability wait of the batch (initial-sync) import path
// (onBlockBatch -> areSidecarsAvailable -> areDataColumnsAvailable). Unlike
// ReceiveBlock (handleDA), that path ignores the das.AvailabilityChecker passed
// by the caller and blocks until the node's data-column storage holds the
// custody columns of the block, which never happens in the harness (no gossip,
// no column fetching). The harness routes the check through the same mocked
// checker it uses for ReceiveBlock. nil in production (one nil check).
var replayDataColumnCheck func(ctx context.Context, avs das.AvailabilityChecker, b consensusblocks.ROBlock) error
