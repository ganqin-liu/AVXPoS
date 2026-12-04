// Package trace provides an opt-in, low-overhead JSONL recorder for BLS
// workload metadata. It deliberately records no signatures, public keys,
// messages, peer identifiers, validator identifiers, or network addresses.
package trace

import (
	"bufio"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"sync"
	"sync/atomic"
	"time"
)

const (
	// SchemaVersion is incremented when the JSONL event schema changes.
	SchemaVersion = 1

	defaultBufferSize    = 65536
	defaultFlushInterval = time.Second

	traceFileEnv          = "PRYSM_BLS_TRACE_FILE"
	traceBufferEnv        = "PRYSM_BLS_TRACE_BUFFER"
	traceFlushIntervalEnv = "PRYSM_BLS_TRACE_FLUSH_INTERVAL"
	backendEnv            = "PRYSM_BLS_BACKEND"
)

// Event is one anonymous workload measurement. Fields that do not apply to a
// particular Kind are omitted from the JSON output.
type Event struct {
	Schema            int            `json:"schema"`
	TimeUnixNano      int64          `json:"time_unix_ns"`
	Kind              string         `json:"kind"`
	API               string         `json:"api,omitempty"`
	Backend           string         `json:"backend,omitempty"`
	Source            string         `json:"source,omitempty"`
	FlushReason       string         `json:"flush_reason,omitempty"`
	Outcome           string         `json:"outcome,omitempty"`
	ErrorClass        string         `json:"error_class,omitempty"`
	Requests          int            `json:"requests,omitempty"`
	Items             int            `json:"items,omitempty"`
	PublicKeys        int            `json:"public_keys,omitempty"`
	UniqueMessages    int            `json:"unique_messages,omitempty"`
	BeforeDedup       int            `json:"before_dedup,omitempty"`
	AfterDedup        int            `json:"after_dedup,omitempty"`
	AfterAggregation  int            `json:"after_aggregation,omitempty"`
	DuplicatesRemoved int            `json:"duplicates_removed,omitempty"`
	DurationNS        int64          `json:"duration_ns,omitempty"`
	AggregationNS     int64          `json:"aggregation_ns,omitempty"`
	VerificationNS    int64          `json:"verification_ns,omitempty"`
	QueueWaitP50NS    int64          `json:"queue_wait_p50_ns,omitempty"`
	QueueWaitP95NS    int64          `json:"queue_wait_p95_ns,omitempty"`
	QueueWaitMaxNS    int64          `json:"queue_wait_max_ns,omitempty"`
	FallbackChecks    int            `json:"fallback_checks,omitempty"`
	InvalidItems      int            `json:"invalid_items,omitempty"`
	DescriptionCounts map[string]int `json:"description_counts,omitempty"`
	DroppedEvents     uint64         `json:"dropped_events,omitempty"`
}

// Options configures a Recorder.
type Options struct {
	Path          string
	BufferSize    int
	FlushInterval time.Duration
	Backend       string
}

// Recorder asynchronously appends events to a JSONL file. Emit never blocks:
// when the channel is full, the event is dropped and reported later through a
// tracer_stats event.
type Recorder struct {
	events    chan Event
	done      chan struct{}
	file      *os.File
	writer    *bufio.Writer
	backend   string
	flush     time.Duration
	dropped   atomic.Uint64
	closed    atomic.Bool
	closeOnce sync.Once
	wg        sync.WaitGroup
}

var (
	globalOnce     sync.Once
	globalRecorder atomic.Pointer[Recorder]
)

// NewRecorder creates and starts a recorder. The parent directory is created
// with mode 0750 and the trace file with mode 0600.
func NewRecorder(opts Options) (*Recorder, error) {
	if strings.TrimSpace(opts.Path) == "" {
		return nil, errors.New("trace path is empty")
	}
	if opts.BufferSize <= 0 {
		opts.BufferSize = defaultBufferSize
	}
	if opts.FlushInterval <= 0 {
		opts.FlushInterval = defaultFlushInterval
	}
	parent := filepath.Dir(opts.Path)
	if err := os.MkdirAll(parent, 0o750); err != nil {
		return nil, fmt.Errorf("create trace directory: %w", err)
	}
	file, err := os.OpenFile(opts.Path, os.O_APPEND|os.O_CREATE|os.O_WRONLY, 0o600)
	if err != nil {
		return nil, fmt.Errorf("open trace file: %w", err)
	}
	if err := file.Chmod(0o600); err != nil {
		_ = file.Close()
		return nil, fmt.Errorf("set trace file permissions: %w", err)
	}
	recorder := &Recorder{
		events:  make(chan Event, opts.BufferSize),
		done:    make(chan struct{}),
		file:    file,
		writer:  bufio.NewWriterSize(file, 256*1024),
		backend: normalizeBackend(opts.Backend),
		flush:   opts.FlushInterval,
	}
	recorder.wg.Add(1)
	go recorder.run()
	return recorder, nil
}

// Enabled reports whether the process-wide recorder is active. It is enabled
// only when PRYSM_BLS_TRACE_FILE is non-empty.
func Enabled() bool {
	globalOnce.Do(initGlobal)
	return globalRecorder.Load() != nil
}

// Emit submits an event to the process-wide recorder without blocking. It
// returns false when tracing is disabled or the recorder buffer is full.
func Emit(event Event) bool {
	globalOnce.Do(initGlobal)
	recorder := globalRecorder.Load()
	if recorder == nil {
		return false
	}
	return recorder.Emit(event)
}

// Emit submits an event without blocking.
func (r *Recorder) Emit(event Event) bool {
	if r == nil || r.closed.Load() {
		return false
	}
	if event.Schema == 0 {
		event.Schema = SchemaVersion
	}
	if event.TimeUnixNano == 0 {
		event.TimeUnixNano = time.Now().UnixNano()
	}
	if event.Backend == "" {
		event.Backend = r.backend
	}
	select {
	case r.events <- event:
		return true
	default:
		r.dropped.Add(1)
		return false
	}
}

// Close flushes queued events and closes the trace file.
func (r *Recorder) Close() error {
	if r == nil {
		return nil
	}
	r.closeOnce.Do(func() {
		r.closed.Store(true)
		close(r.done)
	})
	r.wg.Wait()
	return r.file.Close()
}

func initGlobal() {
	path := strings.TrimSpace(os.Getenv(traceFileEnv))
	if path == "" {
		return
	}
	bufferSize := parsePositiveInt(os.Getenv(traceBufferEnv), defaultBufferSize)
	flushInterval := parsePositiveDuration(os.Getenv(traceFlushIntervalEnv), defaultFlushInterval)
	recorder, err := NewRecorder(Options{
		Path:          path,
		BufferSize:    bufferSize,
		FlushInterval: flushInterval,
		Backend:       os.Getenv(backendEnv),
	})
	if err != nil {
		_, _ = fmt.Fprintf(os.Stderr, "BLS trace disabled: %v\n", err)
		return
	}
	globalRecorder.Store(recorder)
}

func (r *Recorder) run() {
	defer r.wg.Done()
	ticker := time.NewTicker(r.flush)
	defer ticker.Stop()
	for {
		select {
		case event := <-r.events:
			r.writeEvent(event)
		case <-ticker.C:
			r.writeDropStats()
			_ = r.writer.Flush()
		case <-r.done:
			for {
				select {
				case event := <-r.events:
					r.writeEvent(event)
				default:
					r.writeDropStats()
					_ = r.writer.Flush()
					_ = r.file.Sync()
					return
				}
			}
		}
	}
}

func (r *Recorder) writeEvent(event Event) {
	encoded, err := json.Marshal(event)
	if err != nil {
		r.dropped.Add(1)
		return
	}
	_, _ = r.writer.Write(encoded)
	_ = r.writer.WriteByte('\n')
}

func (r *Recorder) writeDropStats() {
	dropped := r.dropped.Swap(0)
	if dropped == 0 {
		return
	}
	r.writeEvent(Event{
		Schema:        SchemaVersion,
		TimeUnixNano:  time.Now().UnixNano(),
		Kind:          "tracer_stats",
		Backend:       r.backend,
		DroppedEvents: dropped,
	})
}

func parsePositiveInt(value string, fallback int) int {
	parsed, err := strconv.Atoi(strings.TrimSpace(value))
	if err != nil || parsed <= 0 {
		return fallback
	}
	return parsed
}

func parsePositiveDuration(value string, fallback time.Duration) time.Duration {
	parsed, err := time.ParseDuration(strings.TrimSpace(value))
	if err != nil || parsed <= 0 {
		return fallback
	}
	return parsed
}

func normalizeBackend(value string) string {
	switch strings.ToLower(strings.TrimSpace(value)) {
	case "avx":
		return "avx"
	default:
		return "blst"
	}
}

// Outcome classifies a verification result without recording an error string.
func Outcome(valid bool, err error) string {
	if err != nil {
		return "error"
	}
	if valid {
		return "valid"
	}
	return "invalid"
}

// ErrorClass returns a deliberately coarse error category. Error messages are
// never recorded because some Prysm errors include signatures or public keys.
func ErrorClass(err error) string {
	if err == nil {
		return ""
	}
	return "verification_error"
}

// DescriptionCounts maps Prysm's fixed signature descriptions to a bounded set
// of anonymous categories. Unrecognized strings are counted as "other" and are
// never copied into the trace.
func DescriptionCounts(descriptions []string) map[string]int {
	if len(descriptions) == 0 {
		return nil
	}
	counts := make(map[string]int)
	for _, description := range descriptions {
		counts[descriptionCategory(description)]++
	}
	return counts
}

func descriptionCategory(description string) string {
	switch strings.ToLower(strings.TrimSpace(description)) {
	case "block signature":
		return "block"
	case "randao signature":
		return "randao"
	case "selection proof":
		return "selection_proof"
	case "aggregator signature":
		return "aggregator"
	case "attestation signature":
		return "attestation"
	case "blschange signature":
		return "bls_to_execution_change"
	case "sync committee signature":
		return "sync_committee"
	case "sync selection proof":
		return "sync_selection_proof"
	case "sync committee contribution signature":
		return "sync_contribution"
	case "sync committee aggregator signature":
		return "sync_aggregator"
	case "bls aggregated signature":
		return "same_message_aggregate"
	case "unknown signature":
		return "unknown"
	default:
		return "other"
	}
}
