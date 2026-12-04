package sync

// Invalid-batch pollution harness.
//
// Drives the REAL gossip batch verifier of this tree -- verifierRoutine and
// validateWithBatchVerifier in batch_verifier.go, i.e. the 5 ms ticker flush
// (or PRYSM_BLS_FLUSH_MS when the flush-interval patch is applied), the
// batchVerifierLimit cut-off, join/dedup/aggregate, the single aggregated
// Verify and the per-item fallback after a failed batch -- with a synthetic
// mixed stream of single-signature "attestation" sets.
//
// The harness is opt-in: it runs only when POLLUTION_OUT names an output
// directory. Everything else is configured by environment variables
// (see pollutionConfigFromEnv). It writes:
//   items.csv   one row per submitted item: arrival, call, done timestamps,
//               invalid flag, verdict
//   queue.csv   1 ms samples of len(signatureChan) and in-flight items
//   meta.json   configuration, backend, counts, assertions
// The BLS trace recorder (PRYSM_BLS_TRACE_FILE) adds gossip_batch and
// gossip_fallback events for batch-level timing.

import (
	"context"
	"crypto/sha256"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"math"
	"math/rand"
	"os"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	gosync "sync"
	"sync/atomic"
	"testing"
	"time"

	"github.com/OffchainLabs/prysm/v7/beacon-chain/core/signing"
	"github.com/OffchainLabs/prysm/v7/crypto/bls"
	"github.com/OffchainLabs/prysm/v7/crypto/bls/blst"
	blstrace "github.com/OffchainLabs/prysm/v7/crypto/bls/trace"
	pubsub "github.com/libp2p/go-libp2p-pubsub"
)

type pollutionConfig struct {
	Ratio         float64 `json:"ratio"`           // POLLUTION_RATIO       fraction of invalid items (0, 0.001, 0.01, 0.1)
	Position      string  `json:"position"`        // POLLUTION_POSITION    random | clustered
	Rate          float64 `json:"rate_per_s"`      // POLLUTION_RATE        Poisson arrival rate, items/s (2400 = 12 per 5 ms)
	DurationS     float64 `json:"duration_s"`      // POLLUTION_DURATION_S  length of the stream
	Msgs          int     `json:"messages"`        // POLLUTION_MSGS        distinct messages live at any time
	MainMsgProb   float64 `json:"main_msg_prob"`   // POLLUTION_MAIN_PROB   probability that an item signs message 0
	RotateMS      int     `json:"rotate_ms"`       // POLLUTION_ROTATE_MS   message pool rotation period
	Keys          int     `json:"keys"`            // POLLUTION_KEYS        distinct signing keys
	Cluster       int     `json:"cluster"`         // POLLUTION_CLUSTER     consecutive invalid items per cluster (clustered mode)
	InvalidKind   string  `json:"invalid_kind"`    // POLLUTION_INVALID     wrongsig | malformed
	Seed          int64   `json:"seed"`            // POLLUTION_SEED
	Limit         int     `json:"batch_limit"`     // POLLUTION_LIMIT       batchVerifierLimit (Prysm default 1000)
	Spin          bool    `json:"spin"`            // POLLUTION_SPIN        spin-wait for sub-200us gaps (1) or sleep only (0)
	QueueSampleUS int     `json:"queue_sample_us"` // POLLUTION_QSAMPLE_US  queue sampler period
	FlushMS       string  `json:"flush_ms_env"`    // PRYSM_BLS_FLUSH_MS (informational; used by the patched verifierRoutine)
}

func envFloat(name string, def float64) float64 {
	if v := strings.TrimSpace(os.Getenv(name)); v != "" {
		f, err := strconv.ParseFloat(v, 64)
		if err == nil {
			return f
		}
	}
	return def
}

func envInt(name string, def int) int {
	if v := strings.TrimSpace(os.Getenv(name)); v != "" {
		i, err := strconv.Atoi(v)
		if err == nil {
			return i
		}
	}
	return def
}

func envStr(name, def string) string {
	if v := strings.TrimSpace(os.Getenv(name)); v != "" {
		return v
	}
	return def
}

func pollutionConfigFromEnv() pollutionConfig {
	return pollutionConfig{
		Ratio:         envFloat("POLLUTION_RATIO", 0),
		Position:      envStr("POLLUTION_POSITION", "random"),
		Rate:          envFloat("POLLUTION_RATE", 2400),
		DurationS:     envFloat("POLLUTION_DURATION_S", 10),
		Msgs:          envInt("POLLUTION_MSGS", 4),
		MainMsgProb:   envFloat("POLLUTION_MAIN_PROB", 0.8),
		RotateMS:      envInt("POLLUTION_ROTATE_MS", 2000),
		Keys:          envInt("POLLUTION_KEYS", 1024),
		Cluster:       envInt("POLLUTION_CLUSTER", 12),
		InvalidKind:   envStr("POLLUTION_INVALID", "wrongsig"),
		Seed:          int64(envInt("POLLUTION_SEED", 1)),
		Limit:         envInt("POLLUTION_LIMIT", 1000),
		Spin:          envInt("POLLUTION_SPIN", 1) == 1,
		QueueSampleUS: envInt("POLLUTION_QSAMPLE_US", 1000),
		FlushMS:       os.Getenv("PRYSM_BLS_FLUSH_MS"),
	}
}

type pollutionItem struct {
	arrivalNS int64 // sender's scheduled arrival (unix ns)
	callNS    int64 // validateWithBatchVerifier entered (unix ns)
	doneNS    int64 // verdict returned (unix ns)
	rotation  int32
	message   int32
	invalid   bool
	accepted  bool
	errored   bool
}

type pollutionQueueSample struct {
	tNS      int64
	chanLen  int32
	inFlight int32
}

// signatureTable holds pre-signed material so that the sender never signs.
// column m < Msgs: valid signature of key k over message m of rotation r;
// column Msgs: signature of key k over the rotation's decoy message, used as
// a well-formed but WRONG signature for any message of the pool.
type signatureTable struct {
	msgs [][][32]byte // [rotation][message]
	sigs [][][][]byte // [rotation][key][column]
	keys []bls.SecretKey
	pubs []bls.PublicKey
}

func buildSignatureTable(rng *rand.Rand, rotations, keys, msgs int) (*signatureTable, error) {
	tbl := &signatureTable{}
	for i := 0; i < keys; i++ {
		k, err := bls.RandKey()
		if err != nil {
			return nil, err
		}
		tbl.keys = append(tbl.keys, k)
		tbl.pubs = append(tbl.pubs, k.PublicKey())
	}
	tbl.msgs = make([][][32]byte, rotations)
	for r := 0; r < rotations; r++ {
		tbl.msgs[r] = make([][32]byte, msgs+1) // +1 decoy
		for m := range tbl.msgs[r] {
			var b [32]byte
			rng.Read(b[:])
			tbl.msgs[r][m] = b
		}
	}
	tbl.sigs = make([][][][]byte, rotations)
	for r := range tbl.sigs {
		tbl.sigs[r] = make([][][]byte, keys)
		for k := range tbl.sigs[r] {
			tbl.sigs[r][k] = make([][]byte, msgs+1)
		}
	}
	// Sign in parallel; signing is not part of the measured path.
	workers := runtime.GOMAXPROCS(0)
	var wg gosync.WaitGroup
	for w := 0; w < workers; w++ {
		wg.Add(1)
		go func(w int) {
			defer wg.Done()
			for r := 0; r < rotations; r++ {
				for k := w; k < keys; k += workers {
					for m := 0; m <= msgs; m++ {
						tbl.sigs[r][k][m] = tbl.keys[k].Sign(tbl.msgs[r][m][:]).Marshal()
					}
				}
			}
		}(w)
	}
	wg.Wait()
	return tbl, nil
}

func malformedSignature(rng *rand.Rand) []byte {
	// 96 random bytes: not a valid compressed G2 point with overwhelming
	// probability; fails in signature decoding (aggregation_error path when
	// aggregated with other signatures over the same message, verification
	// error otherwise).
	b := make([]byte, 96)
	rng.Read(b)
	b[0] |= 0x80 // compressed flag set, so the decoder attempts a point
	return b
}

func TestPollutionHarness(t *testing.T) {
	outDir := strings.TrimSpace(os.Getenv("POLLUTION_OUT"))
	if outDir == "" {
		t.Skip("set POLLUTION_OUT=<dir> to run the invalid-batch pollution harness")
	}
	cfg := pollutionConfigFromEnv()
	if cfg.Msgs < 1 || cfg.Keys < 1 || cfg.Rate <= 0 || cfg.DurationS <= 0 || cfg.Limit < 1 {
		t.Fatalf("bad configuration: %+v", cfg)
	}
	if cfg.Position != "random" && cfg.Position != "clustered" {
		t.Fatalf("POLLUTION_POSITION must be random or clustered, got %q", cfg.Position)
	}
	if cfg.InvalidKind != "wrongsig" && cfg.InvalidKind != "malformed" {
		t.Fatalf("POLLUTION_INVALID must be wrongsig or malformed, got %q", cfg.InvalidKind)
	}
	if err := os.MkdirAll(outDir, 0o750); err != nil {
		t.Fatal(err)
	}
	rng := rand.New(rand.NewSource(cfg.Seed))
	duration := time.Duration(cfg.DurationS * float64(time.Second))
	rotate := time.Duration(cfg.RotateMS) * time.Millisecond
	rotations := int(math.Ceil(float64(duration)/float64(rotate))) + 1

	prepStart := time.Now()
	tbl, err := buildSignatureTable(rng, rotations, cfg.Keys, cfg.Msgs)
	if err != nil {
		t.Fatal(err)
	}
	prepDuration := time.Since(prepStart)

	// Sanity: a valid set verifies and a wrong-signature set does not, on this backend.
	{
		good := &bls.SignatureBatch{Messages: [][32]byte{tbl.msgs[0][0]}, PublicKeys: []bls.PublicKey{tbl.pubs[0]}, Signatures: [][]byte{tbl.sigs[0][0][0]}, Descriptions: []string{signing.AttestationSignature}}
		ok, err := good.Verify()
		if err != nil || !ok {
			t.Fatalf("self-check: valid set rejected (ok=%v err=%v)", ok, err)
		}
		bad := &bls.SignatureBatch{Messages: [][32]byte{tbl.msgs[0][0]}, PublicKeys: []bls.PublicKey{tbl.pubs[0]}, Signatures: [][]byte{tbl.sigs[0][0][cfg.Msgs]}, Descriptions: []string{signing.AttestationSignature}}
		ok, err = bad.Verify()
		if err == nil && ok {
			t.Fatalf("self-check: wrong-signature set accepted")
		}
	}

	ctx, cancel := context.WithCancel(context.Background())
	svc := &Service{
		ctx:           ctx,
		cfg:           &config{batchVerifierLimit: cfg.Limit},
		cancel:        cancel,
		signatureChan: make(chan *signatureVerifier, cfg.Limit),
	}
	go svc.verifierRoutine()

	capacity := int(cfg.Rate*cfg.DurationS*1.3) + 1000
	items := make([]pollutionItem, capacity)
	var submitted, completed atomic.Int64

	// Queue sampler.
	samples := make([]pollutionQueueSample, 0, int(cfg.DurationS*1e6/float64(cfg.QueueSampleUS))+1000)
	samplerDone := make(chan struct{})
	samplerStop := make(chan struct{})
	go func() {
		defer close(samplerDone)
		tick := time.NewTicker(time.Duration(cfg.QueueSampleUS) * time.Microsecond)
		defer tick.Stop()
		for {
			select {
			case <-samplerStop:
				return
			case now := <-tick.C:
				samples = append(samples, pollutionQueueSample{
					tNS:      now.UnixNano(),
					chanLen:  int32(len(svc.signatureChan)),
					inFlight: int32(submitted.Load() - completed.Load()),
				})
			}
		}
	}()

	// Sender: Poisson arrivals.
	var wg gosync.WaitGroup
	clusterPeriod := time.Duration(0)
	if cfg.Position == "clustered" && cfg.Ratio > 0 {
		clusterPeriod = time.Duration(float64(cfg.Cluster) / (cfg.Ratio * cfg.Rate) * float64(time.Second))
	}
	start := time.Now()
	nextCluster := start.Add(time.Duration(rng.Float64() * float64(clusterPeriod)))
	clusterRemaining := 0
	next := start
	n := 0
	invalidPlanned := 0
	clustersStarted := 0
	for n < capacity {
		gap := rng.ExpFloat64() / cfg.Rate // seconds
		next = next.Add(time.Duration(gap * float64(time.Second)))
		if next.Sub(start) > duration {
			break
		}
		// wait until next
		for {
			d := time.Until(next)
			if d <= 0 {
				break
			}
			switch {
			case !cfg.Spin:
				time.Sleep(d)
			case d > 200*time.Microsecond:
				time.Sleep(d - 150*time.Microsecond)
			default:
				runtime.Gosched()
			}
		}
		elapsed := next.Sub(start)
		r := int(elapsed / rotate)
		if r >= rotations {
			r = rotations - 1
		}
		m := 0
		if cfg.Msgs > 1 && rng.Float64() >= cfg.MainMsgProb {
			m = 1 + rng.Intn(cfg.Msgs-1)
		}
		k := rng.Intn(cfg.Keys)
		invalid := false
		switch cfg.Position {
		case "random":
			invalid = cfg.Ratio > 0 && rng.Float64() < cfg.Ratio
		case "clustered":
			if clusterPeriod > 0 && !next.Before(nextCluster) {
				clusterRemaining = cfg.Cluster
				nextCluster = nextCluster.Add(clusterPeriod)
				clustersStarted++
			}
			if clusterRemaining > 0 {
				invalid = true
				clusterRemaining--
			}
		}
		var sig []byte
		switch {
		case !invalid:
			sig = tbl.sigs[r][k][m]
		case cfg.InvalidKind == "wrongsig":
			sig = tbl.sigs[r][k][cfg.Msgs] // signature over the decoy message
		default:
			sig = malformedSignature(rng)
		}
		set := &bls.SignatureBatch{
			Messages:     [][32]byte{tbl.msgs[r][m]},
			PublicKeys:   []bls.PublicKey{tbl.pubs[k]},
			Signatures:   [][]byte{sig},
			Descriptions: []string{signing.AttestationSignature},
		}
		it := &items[n]
		it.arrivalNS = time.Now().UnixNano()
		it.rotation = int32(r)
		it.message = int32(m)
		it.invalid = invalid
		if invalid {
			invalidPlanned++
		}
		n++
		submitted.Add(1)
		wg.Add(1)
		go func(it *pollutionItem, set *bls.SignatureBatch) {
			defer wg.Done()
			it.callNS = time.Now().UnixNano()
			res, err := svc.validateWithBatchVerifier(ctx, "attestation", set)
			it.doneNS = time.Now().UnixNano()
			it.accepted = res == pubsub.ValidationAccept
			it.errored = err != nil
			completed.Add(1)
		}(it, set)
	}
	sendEnd := time.Now()
	waitDone := make(chan struct{})
	go func() { wg.Wait(); close(waitDone) }()
	select {
	case <-waitDone:
	case <-time.After(60 * time.Second):
		t.Errorf("timeout: %d of %d items still in flight after 60 s", submitted.Load()-completed.Load(), n)
	}
	drainEnd := time.Now()
	close(samplerStop)
	<-samplerDone
	cancel()
	items = items[:n]

	// Counts and assertions.
	var validAcc, validRej, invAcc, invRej, errs int
	for i := range items {
		it := &items[i]
		if it.doneNS == 0 {
			continue
		}
		if it.errored {
			errs++
		}
		switch {
		case !it.invalid && it.accepted:
			validAcc++
		case !it.invalid && !it.accepted:
			validRej++
		case it.invalid && it.accepted:
			invAcc++
		default:
			invRej++
		}
	}
	if invAcc != 0 {
		t.Errorf("CORRECTNESS: %d invalid items were ACCEPTED", invAcc)
	}
	if validRej != 0 {
		t.Errorf("CORRECTNESS: %d valid items were REJECTED", validRej)
	}

	// Outputs.
	itemsPath := filepath.Join(outDir, "items.csv")
	f, err := os.Create(itemsPath)
	if err != nil {
		t.Fatal(err)
	}
	fmt.Fprintln(f, "id,arrival_ns,call_ns,done_ns,rotation,message,invalid,accepted,errored")
	for i := range items {
		it := &items[i]
		fmt.Fprintf(f, "%d,%d,%d,%d,%d,%d,%d,%d,%d\n", i, it.arrivalNS, it.callNS, it.doneNS, it.rotation, it.message, b2i(it.invalid), b2i(it.accepted), b2i(it.errored))
	}
	f.Close()
	q, err := os.Create(filepath.Join(outDir, "queue.csv"))
	if err != nil {
		t.Fatal(err)
	}
	fmt.Fprintln(q, "t_ns,chan_len,in_flight")
	for _, s := range samples {
		fmt.Fprintf(q, "%d,%d,%d\n", s.tNS, s.chanLen, s.inFlight)
	}
	q.Close()

	host, _ := os.Hostname()
	meta := map[string]any{
		"config":               cfg,
		"backend_active":       blst.ActiveBackend(),
		"backend_env":          os.Getenv("PRYSM_BLS_BACKEND"),
		"trace_enabled":        blstrace.Enabled(),
		"trace_file":           os.Getenv("PRYSM_BLS_TRACE_FILE"),
		"gomaxprocs":           runtime.GOMAXPROCS(0),
		"numcpu":               runtime.NumCPU(),
		"hostname":             host,
		"go_version":           runtime.Version(),
		"start_unix_ns":        start.UnixNano(),
		"send_end_unix_ns":     sendEnd.UnixNano(),
		"drain_end_unix_ns":    drainEnd.UnixNano(),
		"prep_signing_ms":      prepDuration.Milliseconds(),
		"rotations":            rotations,
		"submitted":            n,
		"invalid_planned":      invalidPlanned,
		"clusters_started":     clustersStarted,
		"cluster_period_ms":    float64(clusterPeriod) / 1e6,
		"valid_accepted":       validAcc,
		"valid_rejected":       validRej,
		"invalid_accepted":     invAcc,
		"invalid_rejected":     invRej,
		"errored":              errs,
		"queue_samples":        len(samples),
		"signature_table_sha":  tableDigest(tbl),
		"capacity_reached":     n >= capacity,
		"effective_rate_per_s": float64(n) / sendEnd.Sub(start).Seconds(),
		"test_pass":            invAcc == 0 && validRej == 0,
	}
	mb, _ := json.MarshalIndent(meta, "", "  ")
	if err := os.WriteFile(filepath.Join(outDir, "meta.json"), mb, 0o640); err != nil {
		t.Fatal(err)
	}
	// Give the asynchronous trace recorder time to flush its 1 s ticker.
	if blstrace.Enabled() {
		time.Sleep(1500 * time.Millisecond)
	}
	t.Logf("POLLUTION backend=%s ratio=%g pos=%s rate=%g items=%d valid_acc=%d valid_rej=%d inv_acc=%d inv_rej=%d", blst.ActiveBackend(), cfg.Ratio, cfg.Position, cfg.Rate, n, validAcc, validRej, invAcc, invRej)
}

func b2i(b bool) int {
	if b {
		return 1
	}
	return 0
}

func tableDigest(tbl *signatureTable) string {
	h := sha256.New()
	var buf [8]byte
	binary.LittleEndian.PutUint64(buf[:], uint64(len(tbl.keys)))
	h.Write(buf[:])
	for _, p := range tbl.pubs {
		h.Write(p.Marshal())
	}
	for _, r := range tbl.msgs {
		for _, m := range r {
			h.Write(m[:])
		}
	}
	return fmt.Sprintf("%x", h.Sum(nil))[:16]
}
