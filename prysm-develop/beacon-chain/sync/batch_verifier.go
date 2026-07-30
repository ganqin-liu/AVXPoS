package sync

import (
	"context"
	"sort"
	"time"

	"github.com/OffchainLabs/prysm/v7/consensus-types/blocks"
	"github.com/OffchainLabs/prysm/v7/crypto/bls"
	blstrace "github.com/OffchainLabs/prysm/v7/crypto/bls/trace"
	"github.com/OffchainLabs/prysm/v7/monitoring/tracing"
	"github.com/OffchainLabs/prysm/v7/monitoring/tracing/trace"
	pubsub "github.com/libp2p/go-libp2p-pubsub"
	"github.com/pkg/errors"
)

const signatureVerificationInterval = 5 * time.Millisecond

type signatureVerifier struct {
	set        *bls.SignatureBatch
	resChan    chan error
	enqueuedAt time.Time
}

type kzgVerifier struct {
	dataColumns []blocks.RODataColumn
	resChan     chan error
}

// A routine that runs in the background to perform batch
// verifications of incoming messages from gossip.
func (s *Service) verifierRoutine() {
	verifierBatch := make([]*signatureVerifier, 0)
	ticker := time.NewTicker(signatureVerificationInterval)
	for {
		select {
		case <-s.ctx.Done():
			// Clean up currently utilised resources.
			ticker.Stop()
			for i := 0; i < len(verifierBatch); i++ {
				verifierBatch[i].resChan <- s.ctx.Err()
			}
			return
		case sig := <-s.signatureChan:
			verifierBatch = append(verifierBatch, sig)
			if len(verifierBatch) >= s.cfg.batchVerifierLimit {
				verifyBatchWithReason(verifierBatch, "limit")
				verifierBatch = []*signatureVerifier{}
			}
		case <-ticker.C:
			if len(verifierBatch) > 0 {
				verifyBatchWithReason(verifierBatch, "timer")
				verifierBatch = []*signatureVerifier{}
			}
		}
	}
}

func (s *Service) validateWithBatchVerifier(ctx context.Context, message string, set *bls.SignatureBatch) (pubsub.ValidationResult, error) {
	_, span := trace.StartSpan(ctx, "sync.validateWithBatchVerifier")
	defer span.End()

	resChan := make(chan error)
	verificationSet := &signatureVerifier{set: set, resChan: resChan}
	if blstrace.Enabled() {
		verificationSet.enqueuedAt = time.Now()
	}
	s.signatureChan <- verificationSet

	resErr := <-resChan
	// If verification fails we fallback to individual verification
	// of each signature set.
	if resErr != nil {
		log.WithError(resErr).Tracef("Could not perform batch verification of %s", message)
		fallbackStarted := time.Time{}
		traceEnabled := blstrace.Enabled()
		if traceEnabled {
			fallbackStarted = time.Now()
		}
		verified, err := set.Verify()
		if traceEnabled {
			blstrace.Emit(blstrace.Event{
				Kind:              "gossip_fallback",
				API:               "verify",
				Source:            "gossip",
				Items:             len(set.Signatures),
				PublicKeys:        len(set.PublicKeys),
				DurationNS:        time.Since(fallbackStarted).Nanoseconds(),
				Outcome:           blstrace.Outcome(verified, err),
				ErrorClass:        blstrace.ErrorClass(err),
				DescriptionCounts: blstrace.DescriptionCounts(set.Descriptions),
			})
		}
		if err != nil {
			verErr := errors.Wrapf(err, "Could not verify %s", message)
			tracing.AnnotateError(span, verErr)
			return pubsub.ValidationReject, verErr
		}
		if !verified {
			verErr := errors.Errorf("Verification of %s failed", message)
			tracing.AnnotateError(span, verErr)
			return pubsub.ValidationReject, verErr
		}
	}
	return pubsub.ValidationAccept, nil
}

func verifyBatch(verifierBatch []*signatureVerifier) {
	verifyBatchWithReason(verifierBatch, "direct")
}

func verifyBatchWithReason(verifierBatch []*signatureVerifier, flushReason string) {
	if len(verifierBatch) == 0 {
		return
	}
	traceEnabled := blstrace.Enabled()
	batchStarted := time.Time{}
	var descriptionCounts map[string]int
	var queueWaits []int64
	if traceEnabled {
		batchStarted = time.Now()
		descriptionCounts = make(map[string]int)
		queueWaits = make([]int64, 0, len(verifierBatch))
	}
	aggSet := bls.NewSet()
	for _, v := range verifierBatch {
		if traceEnabled {
			for category, count := range blstrace.DescriptionCounts(v.set.Descriptions) {
				descriptionCounts[category] += count
			}
			if !v.enqueuedAt.IsZero() {
				queueWaits = append(queueWaits, time.Since(v.enqueuedAt).Nanoseconds())
			}
		}
		aggSet = aggSet.Join(v.set)
	}
	var verificationErr error
	outcome := "valid"
	errorClass := ""
	beforeDedup := 0
	uniqueMessages := 0
	aggregationStarted := time.Time{}
	if traceEnabled {
		beforeDedup = len(aggSet.Signatures)
		uniqueMessages = countUniqueBatchMessages(aggSet.Messages)
		aggregationStarted = time.Now()
	}
	var stats batchAggregationStats
	aggSet, stats, verificationErr = performBatchAggregationWithStats(aggSet)
	aggregationDuration := time.Duration(0)
	if traceEnabled {
		aggregationDuration = time.Since(aggregationStarted)
	}
	verificationDuration := time.Duration(0)
	if verificationErr == nil {
		verificationStarted := time.Time{}
		if traceEnabled {
			verificationStarted = time.Now()
		}
		verified, err := aggSet.Verify()
		if traceEnabled {
			verificationDuration = time.Since(verificationStarted)
		}
		switch {
		case err != nil:
			verificationErr = err
			outcome = "error"
			errorClass = "verification_error"
		case !verified:
			verificationErr = errors.New("batch signature verification failed")
			outcome = "invalid"
		}
	} else {
		outcome = "error"
		errorClass = "aggregation_error"
	}
	if traceEnabled {
		queueP50, queueP95, queueMax := queueWaitQuantiles(queueWaits)
		blstrace.Emit(blstrace.Event{
			Kind:              "gossip_batch",
			API:               "verify_multiple_signatures",
			Source:            "gossip",
			FlushReason:       flushReason,
			Outcome:           outcome,
			ErrorClass:        errorClass,
			Requests:          len(verifierBatch),
			Items:             stats.afterAggregation,
			PublicKeys:        stats.afterAggregation,
			UniqueMessages:    uniqueMessages,
			BeforeDedup:       beforeDedup,
			AfterDedup:        stats.afterDedup,
			AfterAggregation:  stats.afterAggregation,
			DuplicatesRemoved: stats.duplicatesRemoved,
			DurationNS:        time.Since(batchStarted).Nanoseconds(),
			AggregationNS:     aggregationDuration.Nanoseconds(),
			VerificationNS:    verificationDuration.Nanoseconds(),
			QueueWaitP50NS:    queueP50,
			QueueWaitP95NS:    queueP95,
			QueueWaitMaxNS:    queueMax,
			DescriptionCounts: descriptionCounts,
		})
	}
	for i := range verifierBatch {
		verifierBatch[i].resChan <- verificationErr
	}
}

func performBatchAggregation(aggSet *bls.SignatureBatch) (*bls.SignatureBatch, error) {
	set, _, err := performBatchAggregationWithStats(aggSet)
	return set, err
}

type batchAggregationStats struct {
	afterDedup        int
	afterAggregation  int
	duplicatesRemoved int
}

func performBatchAggregationWithStats(aggSet *bls.SignatureBatch) (*bls.SignatureBatch, batchAggregationStats, error) {
	stats := batchAggregationStats{}
	currLen := len(aggSet.Signatures)
	num, aggSet, err := aggSet.RemoveDuplicates()
	if err != nil {
		return nil, stats, err
	}
	stats.afterDedup = len(aggSet.Signatures)
	stats.duplicatesRemoved = num
	duplicatesRemovedCounter.Add(float64(num))
	// Aggregate batches in the provided signature batch.
	aggSet, err = aggSet.AggregateBatch()
	if err != nil {
		return nil, stats, err
	}
	stats.afterAggregation = len(aggSet.Signatures)
	// Record number of signature sets successfully batched.
	if currLen > len(aggSet.Signatures) {
		numberOfSetsAggregated.Observe(float64(currLen - len(aggSet.Signatures)))
	}
	return aggSet, stats, nil
}

func countUniqueBatchMessages(messages [][32]byte) int {
	unique := make(map[[32]byte]struct{}, len(messages))
	for _, message := range messages {
		unique[message] = struct{}{}
	}
	return len(unique)
}

func queueWaitQuantiles(waits []int64) (int64, int64, int64) {
	if len(waits) == 0 {
		return 0, 0, 0
	}
	sort.Slice(waits, func(i, j int) bool { return waits[i] < waits[j] })
	return nearestRank(waits, 0.50), nearestRank(waits, 0.95), waits[len(waits)-1]
}

func nearestRank(values []int64, quantile float64) int64 {
	if len(values) == 0 {
		return 0
	}
	index := int(float64(len(values))*quantile+0.999999999) - 1
	if index < 0 {
		index = 0
	}
	if index >= len(values) {
		index = len(values) - 1
	}
	return values[index]
}
