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
)

// delayBlockForPendingRecovery implements an opt-in, one-shot fault injection
// for mainnet tracing. It delays only the first gossip block subscriber invoked
// after triggerUnix. Attestation gossip remains active, allowing Prysm's real
// missing-block path to populate and later drain blkRootToPendingAtts.
func delayBlockForPendingRecovery(ctx context.Context, slot primitives.Slot) {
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
	log.WithFields(logrus.Fields{
		"slot":       slot,
		"delaySlots": cfg.delaySlots,
		"delay":      delay,
	}).Warn("Delaying beacon block import for pending-attestation recovery experiment")

	outcome := "released"
	timer := time.NewTimer(delay)
	select {
	case <-timer.C:
	case <-ctx.Done():
		outcome = "canceled"
		if !timer.Stop() {
			<-timer.C
		}
	}

	blstrace.Emit(blstrace.Event{
		Kind:       "recovery_block_delay",
		Source:     "pending_attestation",
		Outcome:    outcome,
		Items:      int(cfg.delaySlots),
		DurationNS: time.Since(started).Nanoseconds(),
	})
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
