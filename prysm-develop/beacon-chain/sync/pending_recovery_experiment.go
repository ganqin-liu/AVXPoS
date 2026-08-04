package sync

import (
	"context"
	"os"
	"strconv"
	"strings"
	"sync"
	"sync/atomic"
	"time"

	"github.com/OffchainLabs/prysm/v7/config/params"
	"github.com/OffchainLabs/prysm/v7/consensus-types/primitives"
	blstrace "github.com/OffchainLabs/prysm/v7/crypto/bls/trace"
	"github.com/sirupsen/logrus"
)

const (
	recoveryTriggerUnixEnv = "PRYSM_PENDING_RECOVERY_TRIGGER_UNIX"
	recoveryDelaySlotsEnv  = "PRYSM_PENDING_RECOVERY_DELAY_SLOTS"
)

type pendingRecoveryConfig struct {
	triggerUnix int64
	delaySlots  uint64
}

var (
	pendingRecoveryConfigOnce sync.Once
	pendingRecoveryExperiment pendingRecoveryConfig
	pendingRecoveryTriggered  atomic.Bool
	pendingRecoveryGate       struct {
		sync.RWMutex
		root      [32]byte
		releaseAt time.Time
		active    bool
	}
)

// delayBlockForPendingRecovery implements an opt-in, one-shot fault injection
// for mainnet tracing. It delays only the first gossip block subscriber invoked
// after triggerUnix. Attestation gossip remains active, allowing Prysm's real
// missing-block path to populate and later drain blkRootToPendingAtts. The
// matching req/resp import path observes the same gate, so it cannot make the
// target block available before the configured release time.
func delayBlockForPendingRecovery(ctx context.Context, slot primitives.Slot, root [32]byte) {
	pendingRecoveryConfigOnce.Do(loadPendingRecoveryConfig)
	cfg := pendingRecoveryExperiment
	if cfg.triggerUnix <= 0 || cfg.delaySlots == 0 || time.Now().Unix() < cfg.triggerUnix {
		return
	}
	if !pendingRecoveryTriggered.CompareAndSwap(false, true) {
		return
	}

	delay := time.Duration(cfg.delaySlots*params.BeaconConfig().SecondsPerSlot) * time.Second
	started := time.Now()
	pendingRecoveryGate.Lock()
	pendingRecoveryGate.root = root
	pendingRecoveryGate.releaseAt = started.Add(delay)
	pendingRecoveryGate.active = true
	pendingRecoveryGate.Unlock()
	log.WithFields(logrus.Fields{
		"slot":       slot,
		"delaySlots": cfg.delaySlots,
		"delay":      delay,
	}).Warn("Delaying beacon block import for pending-attestation recovery experiment")

	outcome := "released"
	if !waitForPendingRecoveryBlock(ctx, root) {
		outcome = "canceled"
	}

	blstrace.Emit(blstrace.Event{
		Kind:       "recovery_block_delay",
		Source:     "pending_attestation",
		Outcome:    outcome,
		Items:      int(cfg.delaySlots),
		DurationNS: time.Since(started).Nanoseconds(),
	})
}

// waitForPendingRecoveryBlock applies the active one-shot gate to every block
// ingress path. It returns false only when the caller's context is canceled.
func waitForPendingRecoveryBlock(ctx context.Context, root [32]byte) bool {
	pendingRecoveryGate.RLock()
	active := pendingRecoveryGate.active && pendingRecoveryGate.root == root
	releaseAt := pendingRecoveryGate.releaseAt
	pendingRecoveryGate.RUnlock()
	if !active {
		return true
	}

	delay := time.Until(releaseAt)
	if delay <= 0 {
		return true
	}
	timer := time.NewTimer(delay)
	defer timer.Stop()
	select {
	case <-timer.C:
		return true
	case <-ctx.Done():
		return false
	}
}

func loadPendingRecoveryConfig() {
	triggerUnix, triggerErr := strconv.ParseInt(strings.TrimSpace(os.Getenv(recoveryTriggerUnixEnv)), 10, 64)
	delaySlots, delayErr := strconv.ParseUint(strings.TrimSpace(os.Getenv(recoveryDelaySlotsEnv)), 10, 64)
	if triggerErr != nil || delayErr != nil || triggerUnix <= 0 || delaySlots == 0 || delaySlots > 4 {
		return
	}
	pendingRecoveryExperiment = pendingRecoveryConfig{
		triggerUnix: triggerUnix,
		delaySlots:  delaySlots,
	}
}
