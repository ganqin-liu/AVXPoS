package trace

import (
	"bufio"
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestRecorderWritesAnonymousJSONL(t *testing.T) {
	path := filepath.Join(t.TempDir(), "trace.jsonl")
	recorder, err := NewRecorder(Options{
		Path:          path,
		BufferSize:    8,
		FlushInterval: time.Hour,
		Backend:       "AVX",
	})
	if err != nil {
		t.Fatal(err)
	}
	if !recorder.Emit(Event{
		Kind:              "bls_api",
		API:               "verify_multiple_signatures",
		Items:             16,
		DurationNS:        1234,
		Outcome:           "valid",
		DescriptionCounts: map[string]int{"attestation": 16},
	}) {
		t.Fatal("Emit returned false")
	}
	if err := recorder.Close(); err != nil {
		t.Fatal(err)
	}
	info, err := os.Stat(path)
	if err != nil {
		t.Fatal(err)
	}
	if got := info.Mode().Perm(); got != 0o600 {
		t.Fatalf("trace mode = %o, want 600", got)
	}

	file, err := os.Open(path)
	if err != nil {
		t.Fatal(err)
	}
	defer file.Close()
	scanner := bufio.NewScanner(file)
	if !scanner.Scan() {
		t.Fatal("trace is empty")
	}
	var event Event
	if err := json.Unmarshal(scanner.Bytes(), &event); err != nil {
		t.Fatal(err)
	}
	if event.Schema != SchemaVersion {
		t.Fatalf("schema = %d, want %d", event.Schema, SchemaVersion)
	}
	if event.Backend != "avx" {
		t.Fatalf("backend = %q, want avx", event.Backend)
	}
	if event.Items != 16 || event.DurationNS != 1234 {
		t.Fatalf("unexpected event: %+v", event)
	}
	if scanner.Scan() {
		t.Fatalf("unexpected second event: %s", scanner.Text())
	}
}

func TestDescriptionCountsDoesNotExposeUnknownText(t *testing.T) {
	counts := DescriptionCounts([]string{
		"attestation signature",
		"attestation signature",
		"peer supplied arbitrary text",
		"sync committee signature",
		"bls aggregated signature",
	})
	want := map[string]int{
		"attestation":            2,
		"other":                  1,
		"sync_committee":         1,
		"same_message_aggregate": 1,
	}
	if len(counts) != len(want) {
		t.Fatalf("counts = %#v, want %#v", counts, want)
	}
	for key, value := range want {
		if counts[key] != value {
			t.Fatalf("counts[%q] = %d, want %d", key, counts[key], value)
		}
	}
	if _, exists := counts["peer supplied arbitrary text"]; exists {
		t.Fatal("unknown description leaked into trace categories")
	}
}

func TestOutcome(t *testing.T) {
	if got := Outcome(true, nil); got != "valid" {
		t.Fatalf("Outcome(true, nil) = %q", got)
	}
	if got := Outcome(false, nil); got != "invalid" {
		t.Fatalf("Outcome(false, nil) = %q", got)
	}
	if got := Outcome(false, os.ErrInvalid); got != "error" {
		t.Fatalf("Outcome(false, err) = %q", got)
	}
}
