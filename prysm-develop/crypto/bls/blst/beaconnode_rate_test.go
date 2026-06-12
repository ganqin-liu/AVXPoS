//go:build linux && amd64 && !blst_disabled

package blst_test

import (
	"runtime"
	"sync"
	"sync/atomic"
	"syscall"
	"testing"
	"time"

	"github.com/OffchainLabs/go-bitfield"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/altair"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/blocks"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/helpers"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/signing"
	coretime "github.com/OffchainLabs/prysm/v7/beacon-chain/core/time"
	p2pType "github.com/OffchainLabs/prysm/v7/beacon-chain/p2p/types"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/state"
	"github.com/OffchainLabs/prysm/v7/config/params"
	"github.com/OffchainLabs/prysm/v7/consensus-types/primitives"
	"github.com/OffchainLabs/prysm/v7/crypto/bls"
	ethpb "github.com/OffchainLabs/prysm/v7/proto/prysm/v1alpha1"
	"github.com/OffchainLabs/prysm/v7/testing/require"
	"github.com/OffchainLabs/prysm/v7/testing/util"
	"github.com/OffchainLabs/prysm/v7/time/slots"
)

func TestBeaconNodeAttestationRateSweep(t *testing.T) {
	const (
		batchSize   = 8
		warmup      = 1 * time.Second
		measure     = 4 * time.Second
		workerScale = 1
	)

	rates := []int{10, 20, 40, 80, 160, 320, 640, 1280, 2560}
	baseState, atts := buildElectraAttestationBatchFixtureN(t, batchSize)
	logicalCPUs := runtime.NumCPU()
	workers := workerScale * max(1, runtime.GOMAXPROCS(0))

	t.Logf("attestation_batch_size=%d workers=%d warmup=%s measure=%s logical_cpus=%d",
		len(atts), workers, warmup, measure, logicalCPUs)

	var bestCalls float64
	for _, target := range rates {
		res := runAttestationLoadScenario(t, baseState, atts, workers, logicalCPUs, target, warmup, measure)
		t.Logf("target_calls_per_sec=%d completed_calls_per_sec=%.2f attestation_per_sec=%.2f dropped_calls=%d cpu_util=%.1f%% cpu_cores=%.2f",
			target, res.CompletedCallsPerSec, res.AttestationsPerSec, res.Dropped, res.CPUUtilPct, res.CPUCores)
		if res.CompletedCallsPerSec > bestCalls {
			bestCalls = res.CompletedCallsPerSec
		}
		if float64(target) > bestCalls*1.6 && res.CompletedCallsPerSec < float64(target)*0.85 {
			break
		}
	}
}

func TestBeaconNodeSyncCommitteeRateSweep(t *testing.T) {
	const (
		committeeSize = 512
		warmup        = 1 * time.Second
		measure       = 4 * time.Second
		workerScale   = 1
	)

	rates := []int{10, 20, 40, 80, 160, 320, 640, 1280, 2560, 5120}
	baseState, pks, aggregatedSig := buildSyncCommitteeFixture(t)
	logicalCPUs := runtime.NumCPU()
	workers := workerScale * max(1, runtime.GOMAXPROCS(0))

	t.Logf("sync_committee_size=%d workers=%d warmup=%s measure=%s logical_cpus=%d",
		committeeSize, workers, warmup, measure, logicalCPUs)

	var bestCalls float64
	for _, target := range rates {
		res := runSyncCommitteeLoadScenario(t, baseState, pks, aggregatedSig, workers, logicalCPUs, target, warmup, measure)
		t.Logf("target_calls_per_sec=%d completed_calls_per_sec=%.2f sync_committee_per_sec=%.2f dropped_calls=%d cpu_util=%.1f%% cpu_cores=%.2f",
			target, res.CompletedCallsPerSec, res.AttestationsPerSec, res.Dropped, res.CPUUtilPct, res.CPUCores)
		if res.CompletedCallsPerSec > bestCalls {
			bestCalls = res.CompletedCallsPerSec
		}
		if float64(target) > bestCalls*1.6 && res.CompletedCallsPerSec < float64(target)*0.85 {
			break
		}
	}
}

type attestationLoadResult struct {
	CompletedCallsPerSec float64
	AttestationsPerSec   float64
	Dropped              int64
	CPUUtilPct           float64
	CPUCores             float64
}

func runAttestationLoadScenario(t *testing.T, baseState state.BeaconState, atts []ethpb.Att, workers int, logicalCPUs int, target int, warmup, measure time.Duration) attestationLoadResult {
	t.Helper()

	if workers < 1 {
		workers = 1
	}
	ctx := t.Context()
	tasks := make(chan struct{}, workers)
	errCh := make(chan error, 1)
	var completed int64
	var dropped int64
	var measuring atomic.Bool
	var wg sync.WaitGroup

	reportErr := func(err error) {
		select {
		case errCh <- err:
		default:
		}
	}

	for range workers {
		localState := baseState.Copy()
		wg.Add(1)
		go func(st state.BeaconState) {
			defer wg.Done()
			for range tasks {
				set, err := blocks.AttestationSignatureBatch(ctx, st, atts)
				if err != nil {
					reportErr(err)
					return
				}
				valid, err := set.Verify()
				if err != nil {
					reportErr(err)
					return
				}
				if !valid {
					reportErr(assertionError("attestation batch verification failed"))
					return
				}
				if measuring.Load() {
					atomic.AddInt64(&completed, 1)
				}
			}
		}(localState)
	}

	sendFor := func(d time.Duration) {
		interval := time.Second / time.Duration(target)
		deadline := time.Now().Add(d)
		next := time.Now()
		for time.Now().Before(deadline) {
			if err := readErr(errCh); err != nil {
				t.Fatal(err)
			}
			now := time.Now()
			if now.Before(next) {
				time.Sleep(next.Sub(now))
				continue
			}
			select {
			case tasks <- struct{}{}:
			default:
				atomic.AddInt64(&dropped, 1)
			}
			next = next.Add(interval)
		}
	}

	sendFor(warmup)
	cpuStart := mustProcessCPUTime(t)
	measuring.Store(true)
	measureStart := time.Now()
	sendFor(measure)
	measuring.Store(false)
	close(tasks)
	wg.Wait()
	cpuEnd := mustProcessCPUTime(t)
	measureWall := time.Since(measureStart)

	if err := readErr(errCh); err != nil {
		t.Fatal(err)
	}

	cpuDur := cpuEnd - cpuStart
	cpuCores := cpuDur.Seconds() / measureWall.Seconds()
	return attestationLoadResult{
		CompletedCallsPerSec: float64(atomic.LoadInt64(&completed)) / measureWall.Seconds(),
		AttestationsPerSec:   float64(atomic.LoadInt64(&completed)*int64(len(atts))) / measureWall.Seconds(),
		Dropped:              atomic.LoadInt64(&dropped),
		CPUCores:             cpuCores,
		CPUUtilPct:           cpuCores / float64(logicalCPUs) * 100.0,
	}
}

func runSyncCommitteeLoadScenario(t *testing.T, baseState state.BeaconState, pks []bls.PublicKey, aggregatedSig []byte, workers int, logicalCPUs int, target int, warmup, measure time.Duration) attestationLoadResult {
	t.Helper()

	if workers < 1 {
		workers = 1
	}
	tasks := make(chan struct{}, workers)
	errCh := make(chan error, 1)
	var completed int64
	var dropped int64
	var measuring atomic.Bool
	var wg sync.WaitGroup

	reportErr := func(err error) {
		select {
		case errCh <- err:
		default:
		}
	}

	for range workers {
		localState := baseState.Copy()
		wg.Add(1)
		go func(st state.BeaconState) {
			defer wg.Done()
			for range tasks {
				if err := altair.VerifySyncCommitteeSig(st, pks, aggregatedSig); err != nil {
					reportErr(err)
					return
				}
				if measuring.Load() {
					atomic.AddInt64(&completed, 1)
				}
			}
		}(localState)
	}

	sendFor := func(d time.Duration) {
		interval := time.Second / time.Duration(target)
		deadline := time.Now().Add(d)
		next := time.Now()
		for time.Now().Before(deadline) {
			if err := readErr(errCh); err != nil {
				t.Fatal(err)
			}
			now := time.Now()
			if now.Before(next) {
				time.Sleep(next.Sub(now))
				continue
			}
			select {
			case tasks <- struct{}{}:
			default:
				atomic.AddInt64(&dropped, 1)
			}
			next = next.Add(interval)
		}
	}

	sendFor(warmup)
	cpuStart := mustProcessCPUTime(t)
	measuring.Store(true)
	measureStart := time.Now()
	sendFor(measure)
	measuring.Store(false)
	close(tasks)
	wg.Wait()
	cpuEnd := mustProcessCPUTime(t)
	measureWall := time.Since(measureStart)

	if err := readErr(errCh); err != nil {
		t.Fatal(err)
	}

	cpuDur := cpuEnd - cpuStart
	cpuCores := cpuDur.Seconds() / measureWall.Seconds()
	return attestationLoadResult{
		CompletedCallsPerSec: float64(atomic.LoadInt64(&completed)) / measureWall.Seconds(),
		AttestationsPerSec:   float64(atomic.LoadInt64(&completed)) / measureWall.Seconds(),
		Dropped:              atomic.LoadInt64(&dropped),
		CPUCores:             cpuCores,
		CPUUtilPct:           cpuCores / float64(logicalCPUs) * 100.0,
	}
}

func buildElectraAttestationBatchFixtureN(t *testing.T, n int) (state.BeaconState, []ethpb.Att) {
	t.Helper()

	numValidators := uint64(params.BeaconConfig().SlotsPerEpoch.Mul(8))
	validators := make([]*ethpb.Validator, numValidators)
	_, keys, err := util.DeterministicDepositsAndKeys(numValidators)
	require.NoError(t, err)
	for i := range validators {
		validators[i] = &ethpb.Validator{
			ExitEpoch:             params.BeaconConfig().FarFutureEpoch,
			PublicKey:             keys[i].PublicKey().Marshal(),
			WithdrawalCredentials: make([]byte, 32),
		}
	}

	st, err := util.NewBeaconStateElectra()
	require.NoError(t, err)
	require.NoError(t, st.SetSlot(8))
	require.NoError(t, st.SetValidators(validators))

	domain, err := signing.Domain(st.Fork(), st.Fork().Epoch, params.BeaconConfig().DomainBeaconAttester, st.GenesisValidatorsRoot())
	require.NoError(t, err)

	atts := make([]ethpb.Att, 0, n)
	for slot := 1; len(atts) < n && slot <= 4; slot++ {
		for committeeIndex := 0; len(atts) < n && committeeIndex < 2; committeeIndex++ {
			comm, err := helpers.BeaconCommitteeFromState(t.Context(), st, primitives.Slot(slot), primitives.CommitteeIndex(committeeIndex))
			require.NoError(t, err)

			committeeBits := primitives.NewAttestationCommitteeBits()
			committeeBits.SetBitAt(uint64(committeeIndex), true)
			att := util.HydrateAttestationElectra(&ethpb.AttestationElectra{
				AggregationBits: bitfield.NewBitlist(uint64(len(comm))),
				CommitteeBits:   committeeBits,
				Data: &ethpb.AttestationData{
					Slot: primitives.Slot(slot),
				},
			})
			root, err := signing.ComputeSigningRoot(att.Data, domain)
			require.NoError(t, err)

			sigs := make([]bls.Signature, 0, len(comm))
			for i, idx := range comm {
				att.AggregationBits.SetBitAt(uint64(i), true)
				sigs = append(sigs, keys[idx].Sign(root[:]))
			}
			att.Signature = bls.AggregateSignatures(sigs).Marshal()
			atts = append(atts, att)
		}
	}

	if len(atts) != n {
		t.Fatalf("wanted %d attestations, got %d", n, len(atts))
	}
	return st, atts
}

func buildSyncCommitteeFixture(t *testing.T) (state.BeaconState, []bls.PublicKey, []byte) {
	t.Helper()

	st, privKeys := util.DeterministicGenesisStateAltair(t, params.BeaconConfig().MaxValidatorsPerCommittee)
	require.NoError(t, st.SetSlot(1))

	committee, err := altair.NextSyncCommittee(t.Context(), st)
	require.NoError(t, err)
	require.NoError(t, st.SetCurrentSyncCommittee(committee))

	indices, err := altair.NextSyncCommitteeIndices(t.Context(), st)
	require.NoError(t, err)
	ps := slots.PrevSlot(st.Slot())
	pbr, err := helpers.BlockRootAtSlot(st, ps)
	require.NoError(t, err)

	sigs := make([]bls.Signature, len(indices))
	pks := make([]bls.PublicKey, len(indices))
	for i, idx := range indices {
		blockRootBytes := p2pType.SSZBytes(pbr)
		sigBytes, err := signing.ComputeDomainAndSign(st, coretime.CurrentEpoch(st), &blockRootBytes, params.BeaconConfig().DomainSyncCommittee, privKeys[idx])
		require.NoError(t, err)
		sig, err := bls.SignatureFromBytes(sigBytes)
		require.NoError(t, err)
		sigs[i] = sig
		pks[i] = privKeys[idx].PublicKey()
	}

	return st, pks, bls.AggregateSignatures(sigs).Marshal()
}

type assertionError string

func (e assertionError) Error() string { return string(e) }

func readErr(errCh <-chan error) error {
	select {
	case err := <-errCh:
		return err
	default:
		return nil
	}
}

func mustProcessCPUTime(t *testing.T) time.Duration {
	t.Helper()
	var ru syscall.Rusage
	require.NoError(t, syscall.Getrusage(syscall.RUSAGE_SELF, &ru))
	return timevalDuration(ru.Utime) + timevalDuration(ru.Stime)
}

func timevalDuration(tv syscall.Timeval) time.Duration {
	return time.Duration(tv.Sec)*time.Second + time.Duration(tv.Usec)*time.Microsecond
}
