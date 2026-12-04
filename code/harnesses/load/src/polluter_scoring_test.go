package p2p

// Polluter peer-scoring harness.
//
// Question: how many Reject-grade messages can ONE peer deliver before the
// existing admission/peer-scoring machinery cuts it off?
//
// This test drives the real code in-process:
//   * libp2p gossipsub (go-libp2p-pubsub, the version pinned by go.mod) with
//     Prysm's real PeerScoreParams/PeerScoreThresholds (peerScoringParams in
//     gossip_scoring_params.go) and the real per-topic parameters
//     (defaultAggregateSubnetTopicParams / defaultAggregateTopicParams /
//     defaultBlockTopicParams), applied through Topic.SetScoreParams exactly
//     as Service.SubscribeToTopic does (pubsub.go);
//   * two real libp2p hosts (p2ptest.NewTestP2PWithPubsubOptions, TCP on
//     loopback): the "victim" registers a topic validator that returns
//     ValidationReject for every message, the "polluter" publishes fresh
//     messages one at a time;
//   * the victim's periodic score inspector (same callback shape as
//     Service.peerInspector) feeds Prysm's peer-store GossipScorer through
//     SetGossipData, and Prysm's scorers.Service.IsBadPeer decides "bad"
//     (features.EnablePeerScorer = true as in a production node).
//
// Only the pubsub message-id function is replaced (content hash instead of
// Prysm's MsgID, which needs a configured fork digest); scoring does not
// depend on it as long as ids are unique.
//
// Two polluter behaviours are measured (POLLUTION_FLOOD):
//   0 (default): a stock gossipsub publisher. Its publishes reach the victim
//      only while it is in the victim's mesh; the victim prunes negatively
//      scored peers at its next heartbeat (700 ms), so the cut-off is timing-
//      bound (how many rejects fit in one heartbeat period), not threshold-
//      bound.
//   1: the polluter is built with pubsub.WithFloodPublish(true), i.e. it
//      pushes every message to every topic peer regardless of mesh state.
//      This models an adversarial client; the victim then accepts and
//      validates until its gossipsub graylist (GraylistThreshold) drops the
//      peer's RPCs entirely.
// The victim's configuration is Prysm's in both modes.
//
// Opt-in: runs only when POLLUTION_OUT is set. Output: polluter_scoring.json.

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"math/rand"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"sync"
	"testing"
	"time"

	"github.com/OffchainLabs/prysm/v7/beacon-chain/p2p/encoder"
	p2ptest "github.com/OffchainLabs/prysm/v7/beacon-chain/p2p/testing"
	"github.com/OffchainLabs/prysm/v7/config/features"
	pubsub "github.com/libp2p/go-libp2p-pubsub"
	pubsubpb "github.com/libp2p/go-libp2p-pubsub/pb"
	"github.com/libp2p/go-libp2p/core/peer"
)

type polluterStep struct {
	N                 int     `json:"n"`                  // messages published so far by the polluter
	Delivered         bool    `json:"delivered"`          // victim's validator saw this message
	ValidatorCalls    int     `json:"validator_calls"`    // cumulative validator invocations
	Score             float64 `json:"score"`              // victim's libp2p score of the polluter
	InvalidDeliveries float64 `json:"invalid_deliveries"` // P4 counter for the topic
	TopicScore        float64 `json:"topic_score"`        // snapshot topic score (unweighted)
	PrysmBad          bool    `json:"prysm_bad"`          // scorers.Service.IsBadPeer != nil
	BelowGossip       bool    `json:"below_gossip"`       // score < GossipThreshold
	BelowPublish      bool    `json:"below_publish"`      // score < PublishThreshold
	BelowGraylist     bool    `json:"below_graylist"`     // score < GraylistThreshold
	TimeInMeshMS      int64   `json:"time_in_mesh_ms"`    // snapshot TimeInMesh (0 once pruned and re-added)
	PredictedPenalty  float64 `json:"predicted_penalty"`  // -TopicWeight*|InvalidMessageDeliveriesWeight|*n^2 (arithmetic check)
	SinceFirstMS      int64   `json:"since_first_ms"`     // ms elapsed since the first delivered (rejected) message; 0 before it
}

type polluterResult struct {
	Topic                   string         `json:"topic"`
	TopicClass              string         `json:"topic_class"`
	TopicWeight             float64        `json:"topic_weight"`
	InvalidDeliveriesWeight float64        `json:"invalid_message_deliveries_weight"`
	InvalidDeliveriesDecay  float64        `json:"invalid_message_deliveries_decay"`
	GossipThreshold         float64        `json:"gossip_threshold"`
	PublishThreshold        float64        `json:"publish_threshold"`
	GraylistThreshold       float64        `json:"graylist_threshold"`
	PrysmGossipBadThreshold float64        `json:"prysm_gossip_bad_threshold"`
	ActiveValidators        uint64         `json:"active_validators"`
	Steps                   []polluterStep `json:"steps"`
	FirstPrysmBadN          int            `json:"first_prysm_bad_n"`
	FirstBelowGossipN       int            `json:"first_below_gossip_n"`
	FirstBelowPublishN      int            `json:"first_below_publish_n"`
	FirstBelowGraylistN     int            `json:"first_below_graylist_n"`
	FirstUndeliveredN       int            `json:"first_undelivered_n"`
	ValidatorCallsTotal     int            `json:"validator_calls_total"`
	MessagesPublished       int            `json:"messages_published"`
	Notes                   []string       `json:"notes"`
}

func contentMsgID(pmsg *pubsubpb.Message) string {
	h := sha256.Sum256(append([]byte(pmsg.GetTopic()), pmsg.Data...))
	return string(h[:20])
}

func waitFor(timeout time.Duration, cond func() bool) bool {
	deadline := time.Now().Add(timeout)
	for time.Now().Before(deadline) {
		if cond() {
			return true
		}
		time.Sleep(5 * time.Millisecond)
	}
	return cond()
}

func TestPolluterPeerScoring(t *testing.T) {
	outDir := strings.TrimSpace(os.Getenv("POLLUTION_OUT"))
	if outDir == "" {
		t.Skip("set POLLUTION_OUT=<dir> to run the polluter peer-scoring harness")
	}
	if err := os.MkdirAll(outDir, 0o750); err != nil {
		t.Fatal(err)
	}
	activeValidators := uint64(1_100_000)
	if v := os.Getenv("POLLUTION_ACTIVE_VALIDATORS"); v != "" {
		n, err := strconv.ParseUint(v, 10, 64)
		if err != nil {
			t.Fatal(err)
		}
		activeValidators = n
	}
	flood := os.Getenv("POLLUTION_FLOOD") == "1"
	maxMessages := 24
	if v := os.Getenv("POLLUTION_MAX_MESSAGES"); v != "" {
		n, err := strconv.Atoi(v)
		if err != nil {
			t.Fatal(err)
		}
		maxMessages = n
	}
	reset := features.InitWithReset(&features.Flags{EnablePeerScorer: true})
	defer reset()

	digest := [4]byte{0xde, 0xad, 0xbe, 0xef}
	suffix := encoder.ProtocolSuffixSSZSnappy
	cases := []struct {
		class  string
		topic  string
		params *pubsub.TopicScoreParams
	}{
		{"attestation_subnet", fmt.Sprintf(AttestationSubnetTopicFormat, digest, 7) + "/" + suffix, defaultAggregateSubnetTopicParams(activeValidators)},
		{"aggregate_and_proof", fmt.Sprintf(AggregateAndProofSubnetTopicFormat, digest) + "/" + suffix, defaultAggregateTopicParams(activeValidators)},
		{"beacon_block", fmt.Sprintf(BlockSubnetTopicFormat, digest) + "/" + suffix, defaultBlockTopicParams()},
	}
	results := make([]polluterResult, 0, len(cases))
	for _, c := range cases {
		t.Run(c.class, func(t *testing.T) {
			results = append(results, runPolluterScenario(t, c.class, c.topic, c.params, activeValidators, maxMessages, flood))
		})
	}
	b, _ := json.MarshalIndent(map[string]any{
		"results":             results,
		"pubsub_module":       "github.com/libp2p/go-libp2p-pubsub (version pinned in go.mod of this tree)",
		"inspector_period_ms": 25,
		"heartbeat_ms":        gossipSubHeartbeatInterval.Milliseconds(),
		"message_id_fn":       "sha256(topic||data) (replaces Prysm MsgID; scoring independent of id fn)",
		"active_validators":   activeValidators,
		"max_messages":        maxMessages,
	}, "", "  ")
	if err := os.WriteFile(filepath.Join(outDir, "polluter_scoring.json"), b, 0o640); err != nil {
		t.Fatal(err)
	}
}

func runPolluterScenario(t *testing.T, class, topic string, tparams *pubsub.TopicScoreParams, activeValidators uint64, maxMessages int, flood bool) polluterResult {
	ctx := context.Background()
	scoreParams, thresholds := peerScoringParams(nil)
	var mu sync.Mutex
	latest := map[peer.ID]*pubsub.PeerScoreSnapshot{}
	inspect := func(m map[peer.ID]*pubsub.PeerScoreSnapshot) {
		mu.Lock()
		defer mu.Unlock()
		for pid, snap := range m {
			latest[pid] = snap
		}
	}
	victimOpts := []pubsub.Option{
		pubsub.WithMessageIdFn(contentMsgID),
		pubsub.WithGossipSubParams(pubsubGossipParam()),
		pubsub.WithPeerScore(scoreParams, thresholds),
		pubsub.WithPeerScoreInspect(inspect, 25*time.Millisecond),
	}
	polluterOpts := []pubsub.Option{
		pubsub.WithMessageIdFn(contentMsgID),
		pubsub.WithGossipSubParams(pubsubGossipParam()),
	}
	if flood {
		polluterOpts = append(polluterOpts, pubsub.WithFloodPublish(true))
	}
	victim := p2ptest.NewTestP2PWithPubsubOptions(t, victimOpts)
	polluter := p2ptest.NewTestP2PWithPubsubOptions(t, polluterOpts)
	defer func() { _ = victim.Host().Close(); _ = polluter.Host().Close() }()

	vt, err := victim.JoinTopic(topic)
	if err != nil {
		t.Fatal(err)
	}
	if err := vt.SetScoreParams(tparams); err != nil {
		t.Fatal(err)
	}
	var callsMu sync.Mutex
	calls := 0
	seen := map[string]bool{}
	err = victim.PubSub().RegisterTopicValidator(topic, func(_ context.Context, _ peer.ID, msg *pubsub.Message) pubsub.ValidationResult {
		callsMu.Lock()
		calls++
		seen[hex.EncodeToString(msg.Data)] = true
		callsMu.Unlock()
		return pubsub.ValidationReject
	})
	if err != nil {
		t.Fatal(err)
	}
	vsub, err := victim.SubscribeToTopic(topic)
	if err != nil {
		t.Fatal(err)
	}
	defer vsub.Cancel()
	go func() { // drain (nothing is ever accepted, but keep the subscription healthy)
		for {
			if _, err := vsub.Next(ctx); err != nil {
				return
			}
		}
	}()
	if _, err := polluter.JoinTopic(topic); err != nil {
		t.Fatal(err)
	}
	psub, err := polluter.SubscribeToTopic(topic)
	if err != nil {
		t.Fatal(err)
	}
	defer psub.Cancel()
	victim.Connect(polluter)
	pid := polluter.PeerID()
	// Wait until the victim sees the polluter in the topic and in the mesh (one heartbeat).
	if !waitFor(5*time.Second, func() bool {
		for _, p := range victim.PubSub().ListPeers(topic) {
			if p == pid {
				return true
			}
		}
		return false
	}) {
		t.Fatalf("polluter never joined the victim's topic view")
	}
	time.Sleep(2 * gossipSubHeartbeatInterval)

	res := polluterResult{
		Topic: topic, TopicClass: class, TopicWeight: tparams.TopicWeight,
		InvalidDeliveriesWeight: tparams.InvalidMessageDeliveriesWeight,
		InvalidDeliveriesDecay:  tparams.InvalidMessageDeliveriesDecay,
		GossipThreshold:         thresholds.GossipThreshold, PublishThreshold: thresholds.PublishThreshold,
		GraylistThreshold: thresholds.GraylistThreshold, PrysmGossipBadThreshold: -100,
		ActiveValidators: activeValidators,
	}
	rng := rand.New(rand.NewSource(7))
	var firstReject time.Time
	undelivered := 0
	for n := 1; n <= maxMessages; n++ {
		payload := make([]byte, 64)
		rng.Read(payload)
		callsBefore := calls
		if err := polluter.PublishToTopic(ctx, topic, payload); err != nil {
			res.Notes = append(res.Notes, fmt.Sprintf("n=%d publish error: %v", n, err))
		}
		delivered := waitFor(1500*time.Millisecond, func() bool {
			callsMu.Lock()
			defer callsMu.Unlock()
			return calls > callsBefore
		})
		time.Sleep(80 * time.Millisecond) // > 2 inspector periods
		mu.Lock()
		snap := latest[pid]
		mu.Unlock()
		if delivered && firstReject.IsZero() {
			firstReject = time.Now()
		}
		step := polluterStep{N: n, Delivered: delivered}
		if !firstReject.IsZero() {
			step.SinceFirstMS = time.Since(firstReject).Milliseconds()
		}
		callsMu.Lock()
		step.ValidatorCalls = calls
		callsMu.Unlock()
		if snap != nil {
			step.Score = snap.Score
			if ts, ok := snap.Topics[topic]; ok {
				step.InvalidDeliveries = ts.InvalidMessageDeliveries
			}
			// Feed Prysm's peer store exactly like Service.peerInspector.
			victim.Peers().Scorers().GossipScorer().SetGossipData(pid, snap.Score, snap.BehaviourPenalty, convertTopicScores(snap.Topics))
			step.PrysmBad = victim.Peers().Scorers().IsBadPeer(pid) != nil
		} else {
			res.Notes = append(res.Notes, fmt.Sprintf("n=%d no score snapshot yet", n))
		}
		step.BelowGossip = step.Score < thresholds.GossipThreshold
		step.BelowPublish = step.Score < thresholds.PublishThreshold
		step.BelowGraylist = step.Score < thresholds.GraylistThreshold
		step.PredictedPenalty = tparams.TopicWeight * tparams.InvalidMessageDeliveriesWeight * step.InvalidDeliveries * step.InvalidDeliveries
		res.Steps = append(res.Steps, step)
		res.MessagesPublished = n
		if step.PrysmBad && res.FirstPrysmBadN == 0 {
			res.FirstPrysmBadN = n
		}
		if step.BelowGossip && res.FirstBelowGossipN == 0 {
			res.FirstBelowGossipN = n
		}
		if step.BelowPublish && res.FirstBelowPublishN == 0 {
			res.FirstBelowPublishN = n
		}
		if step.BelowGraylist && res.FirstBelowGraylistN == 0 {
			res.FirstBelowGraylistN = n
		}
		if !delivered && res.FirstUndeliveredN == 0 {
			res.FirstUndeliveredN = n
		}
		if delivered {
			undelivered = 0
		} else {
			undelivered++
		}
		if undelivered >= 4 {
			break // the victim no longer validates this peer's messages; stop early
		}
	}
	callsMu.Lock()
	res.ValidatorCallsTotal = calls
	callsMu.Unlock()
	res.Notes = append(res.Notes, fmt.Sprintf("polluter flood_publish=%v", flood))
	t.Logf("POLLUTER %s: prysm_bad@%d gossip@%d publish@%d graylist@%d undelivered@%d validator_calls=%d published=%d",
		class, res.FirstPrysmBadN, res.FirstBelowGossipN, res.FirstBelowPublishN, res.FirstBelowGraylistN, res.FirstUndeliveredN, res.ValidatorCallsTotal, res.MessagesPublished)
	return res
}
