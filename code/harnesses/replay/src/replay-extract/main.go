// Command replay-extract inspects a (copied) Prysm beaconchain.db and extracts
// a fixed replay input: one origin state + origin block (checkpoint-sync
// format, see kv.SaveOrigin) and N consecutive canonical blocks after it.
//
// It is installed into the Prysm tree as cmd/replay-extract/main.go.
//
//	replay-extract inspect --db DIR
//	replay-extract extract --db DIR --root 0x... --count N --out DIR
//	replay-extract fullify --in DIR --api https://beacon-api-host
//
// Prysm stores blinded blocks (execution payload header instead of the full
// payload). "fullify" replaces every blinded block in an extracted input with
// the full SignedBeaconBlock fetched over the beacon API
// (GET /eth/v2/beacon/blocks/{root}, Accept: application/octet-stream) and
// verifies that the full block's hash tree root equals the root recorded from
// the database, so the API cannot substitute a different block.
//
// DIR is the directory containing beaconchain.db (a COPY; the kv store runs
// migrations on open). The tool never writes to the source database.
package main

import (
	"context"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"flag"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"sort"
	"sync"
	"time"

	"github.com/OffchainLabs/prysm/v7/api/server/structs"
	"github.com/OffchainLabs/prysm/v7/beacon-chain/db/kv"
	"github.com/OffchainLabs/prysm/v7/config/params"
	consensusblocks "github.com/OffchainLabs/prysm/v7/consensus-types/blocks"
	"github.com/OffchainLabs/prysm/v7/consensus-types/interfaces"
	"github.com/OffchainLabs/prysm/v7/consensus-types/primitives"
	"github.com/OffchainLabs/prysm/v7/encoding/bytesutil"
	"github.com/OffchainLabs/prysm/v7/encoding/ssz/detect"
	"github.com/OffchainLabs/prysm/v7/runtime/version"
	"github.com/OffchainLabs/prysm/v7/time/slots"
	bolt "go.etcd.io/bbolt"
)

type stateEntry struct {
	Slot uint64 `json:"slot"`
	Root string `json:"root"`
}

type blockEntry struct {
	Index             int    `json:"index"`
	Slot              uint64 `json:"slot"`
	Epoch             uint64 `json:"epoch"`
	Root              string `json:"root"`
	ParentRoot        string `json:"parent_root"`
	StateRoot         string `json:"state_root"`
	File              string `json:"file"`
	Fork              string `json:"fork"`
	Blinded           bool   `json:"blinded"`
	SizeBytes         int    `json:"size_bytes"`
	TransactionsRoot  string `json:"transactions_root,omitempty"`
	Attestations      int    `json:"attestations"`
	SyncBits          int    `json:"sync_committee_bits"`
	BlobCommitments   int    `json:"blob_kzg_commitments"`
	Transactions      int    `json:"transactions"`
	Deposits          int    `json:"deposits"`
	VoluntaryExits    int    `json:"voluntary_exits"`
	BLSChanges        int    `json:"bls_to_execution_changes"`
	AttesterSlashings int    `json:"attester_slashings"`
	ProposerSlashings int    `json:"proposer_slashings"`
	SkippedSlotsSince int    `json:"skipped_slots_since_previous"`
}

type manifest struct {
	SourceDB    string `json:"source_db"`
	ExtractedAt string `json:"extracted_at"`
	Config      string `json:"config"`
	Origin      struct {
		Slot        uint64 `json:"slot"`
		Epoch       uint64 `json:"epoch"`
		Root        string `json:"root"`
		StateRoot   string `json:"state_root"`
		ForkVersion string `json:"fork_version"`
		Fork        string `json:"fork"`
		StateFile   string `json:"state_file"`
		BlockFile   string `json:"block_file"`
		StateBytes  int    `json:"state_bytes"`
		Validators  int    `json:"validators"`
		Justified   uint64 `json:"state_justified_epoch"`
		Finalized   uint64 `json:"state_finalized_epoch"`
		BlockHeader string `json:"latest_block_header_root"`
		Blinded     bool   `json:"blinded"`
		Source      string `json:"block_source,omitempty"`
	} `json:"origin"`
	BlockSource string       `json:"block_source,omitempty"`
	Blocks      []blockEntry `json:"blocks"`
}

func main() {
	if len(os.Args) < 2 {
		fmt.Fprintln(os.Stderr, "usage: replay-extract inspect|extract ...")
		os.Exit(2)
	}
	switch os.Args[1] {
	case "inspect":
		inspect(os.Args[2:])
	case "extract":
		extract(os.Args[2:])
	case "fullify":
		fullify(os.Args[2:])
	default:
		fmt.Fprintln(os.Stderr, "unknown subcommand", os.Args[1])
		os.Exit(2)
	}
}

// listIndices opens the bolt file read-only and lists the slot indices for
// states and blocks. Must be called while no kv.Store has the file open.
func listIndices(dbDir string) ([]stateEntry, map[uint64][]string, error) {
	path := kv.StoreDatafilePath(dbDir)
	db, err := bolt.Open(path, 0600, &bolt.Options{ReadOnly: true, Timeout: 5 * time.Second})
	if err != nil {
		return nil, nil, err
	}
	defer db.Close()
	var states []stateEntry
	blocksBySlot := map[uint64][]string{}
	err = db.View(func(tx *bolt.Tx) error {
		if b := tx.Bucket([]byte("state-slot-indices")); b != nil {
			if err := b.ForEach(func(k, v []byte) error {
				if len(k) == 8 && len(v) >= 32 {
					states = append(states, stateEntry{Slot: binary.BigEndian.Uint64(k), Root: "0x" + hex.EncodeToString(v[:32])})
				}
				return nil
			}); err != nil {
				return err
			}
		}
		if b := tx.Bucket([]byte("block-slot-indices")); b != nil {
			return b.ForEach(func(k, v []byte) error {
				if len(k) != 8 {
					return nil
				}
				slot := binary.BigEndian.Uint64(k)
				for i := 0; i+32 <= len(v); i += 32 {
					blocksBySlot[slot] = append(blocksBySlot[slot], "0x"+hex.EncodeToString(v[i:i+32]))
				}
				return nil
			})
		}
		return nil
	})
	return states, blocksBySlot, err
}

func inspect(args []string) {
	fs := flag.NewFlagSet("inspect", flag.ExitOnError)
	dbDir := fs.String("db", "", "directory containing beaconchain.db (a copy)")
	_ = fs.Parse(args)
	if *dbDir == "" {
		fmt.Fprintln(os.Stderr, "--db required")
		os.Exit(2)
	}
	states, blocksBySlot, err := listIndices(*dbDir)
	must(err)
	ctx := context.Background()
	store, err := kv.NewKVStore(ctx, *dbDir)
	must(err)
	defer store.Close()

	fmt.Printf("config=%s\n", params.BeaconConfig().ConfigName)
	if r, err := store.OriginCheckpointBlockRoot(ctx); err == nil {
		fmt.Printf("origin_checkpoint_block_root=%#x\n", r)
	} else {
		fmt.Printf("origin_checkpoint_block_root=err:%v\n", err)
	}
	if cp, err := store.FinalizedCheckpoint(ctx); err == nil {
		fmt.Printf("finalized_checkpoint epoch=%d root=%#x\n", cp.Epoch, cp.Root)
	}
	if cp, err := store.JustifiedCheckpoint(ctx); err == nil {
		fmt.Printf("justified_checkpoint epoch=%d root=%#x\n", cp.Epoch, cp.Root)
	}
	if hb, err := store.HeadBlock(ctx); err == nil && hb != nil && !hb.IsNil() {
		r, _ := hb.Block().HashTreeRoot()
		fmt.Printf("head_block slot=%d root=%#x blinded=%v\n", hb.Block().Slot(), r, hb.IsBlinded())
	}
	if bs, err := store.BackfillStatus(ctx); err == nil {
		fmt.Printf("backfill_status low_slot=%d origin_slot=%d\n", bs.LowSlot, bs.OriginSlot)
	}
	if s, err := store.LastArchivedSlot(ctx); err == nil {
		fmt.Printf("last_archived_slot=%d\n", s)
	}

	// Block slot coverage.
	slotsSorted := make([]uint64, 0, len(blocksBySlot))
	for s := range blocksBySlot {
		slotsSorted = append(slotsSorted, s)
	}
	sort.Slice(slotsSorted, func(i, j int) bool { return slotsSorted[i] < slotsSorted[j] })
	fmt.Printf("block_slots=%d", len(slotsSorted))
	if len(slotsSorted) > 0 {
		fmt.Printf(" min=%d max=%d", slotsSorted[0], slotsSorted[len(slotsSorted)-1])
	}
	fmt.Println()
	// contiguous ranges allowing gaps <= 8 slots (missed slots are normal)
	if len(slotsSorted) > 0 {
		start, prev := slotsSorted[0], slotsSorted[0]
		cnt := 1
		for _, s := range slotsSorted[1:] {
			if s-prev > 8 {
				fmt.Printf("block_range start=%d end=%d blocks=%d slots=%d\n", start, prev, cnt, prev-start+1)
				start, cnt = s, 0
			}
			prev = s
			cnt++
		}
		fmt.Printf("block_range start=%d end=%d blocks=%d slots=%d\n", start, prev, cnt, prev-start+1)
	}
	multi := 0
	for _, v := range blocksBySlot {
		if len(v) > 1 {
			multi++
		}
	}
	fmt.Printf("slots_with_multiple_blocks=%d\n", multi)

	fmt.Printf("states=%d\n", len(states))
	sort.Slice(states, func(i, j int) bool { return states[i].Slot < states[j].Slot })
	for _, se := range states {
		root := [32]byte{}
		b, _ := hex.DecodeString(se.Root[2:])
		copy(root[:], b)
		line := fmt.Sprintf("state slot=%d root=%s epoch=%d epoch_start=%v", se.Slot, se.Root, se.Slot/uint64(params.BeaconConfig().SlotsPerEpoch), se.Slot%uint64(params.BeaconConfig().SlotsPerEpoch) == 0)
		if store.HasBlock(ctx, root) {
			blk, err := store.Block(ctx, root)
			if err == nil && blk != nil && !blk.IsNil() {
				line += fmt.Sprintf(" block_slot=%d fork=%s blinded=%v", blk.Block().Slot(), version.String(blk.Version()), blk.IsBlinded())
			}
		} else {
			line += " block=missing"
		}
		// Count blocks available in the following 512 slots.
		avail := 0
		for s := se.Slot + 1; s <= se.Slot+512; s++ {
			if _, ok := blocksBySlot[s]; ok {
				avail++
			}
		}
		line += fmt.Sprintf(" blocks_in_next_512_slots=%d", avail)
		fmt.Println(line)
	}
}

func extract(args []string) {
	fs := flag.NewFlagSet("extract", flag.ExitOnError)
	dbDir := fs.String("db", "", "directory containing beaconchain.db (a copy)")
	rootHex := fs.String("root", "", "block root of the origin state (0x...)")
	count := fs.Int("count", 128, "number of blocks to extract after the origin")
	out := fs.String("out", "", "output directory")
	_ = fs.Parse(args)
	if *dbDir == "" || *rootHex == "" || *out == "" {
		fmt.Fprintln(os.Stderr, "--db, --root and --out required")
		os.Exit(2)
	}
	_, blocksBySlot, err := listIndices(*dbDir)
	must(err)
	ctx := context.Background()
	store, err := kv.NewKVStore(ctx, *dbDir)
	must(err)
	defer store.Close()

	rb, err := hex.DecodeString((*rootHex)[2:])
	must(err)
	root := bytesutil.ToBytes32(rb)
	st, err := store.State(ctx, root)
	must(err)
	if st == nil || st.IsNil() {
		fatal("state not found for root %s", *rootHex)
	}
	blk, err := store.Block(ctx, root)
	must(err)
	if blk == nil || blk.IsNil() {
		fatal("origin block not found")
	}
	if blk.Block().Slot() != st.Slot() {
		fatal("origin block slot %d != state slot %d", blk.Block().Slot(), st.Slot())
	}
	stateRoot, err := st.HashTreeRoot(ctx)
	must(err)
	if stateRoot != blk.Block().StateRoot() {
		fatal("state HTR %#x != origin block state_root %#x", stateRoot, blk.Block().StateRoot())
	}
	must(os.MkdirAll(filepath.Join(*out, "blocks"), 0o755))
	stateBytes, err := st.MarshalSSZ()
	must(err)
	must(os.WriteFile(filepath.Join(*out, "origin-state.ssz"), stateBytes, 0o644))
	blockBytes, err := blk.MarshalSSZ()
	must(err)
	must(os.WriteFile(filepath.Join(*out, "origin-block.ssz"), blockBytes, 0o644))

	m := manifest{SourceDB: *dbDir, ExtractedAt: time.Now().UTC().Format(time.RFC3339), Config: params.BeaconConfig().ConfigName}
	m.Origin.Slot = uint64(st.Slot())
	m.Origin.Epoch = uint64(slots.ToEpoch(st.Slot()))
	m.Origin.Root = *rootHex
	m.Origin.StateRoot = fmt.Sprintf("%#x", stateRoot)
	m.Origin.ForkVersion = fmt.Sprintf("%#x", st.Fork().CurrentVersion)
	m.Origin.Fork = version.String(st.Version())
	m.Origin.StateFile = "origin-state.ssz"
	m.Origin.BlockFile = "origin-block.ssz"
	m.Origin.StateBytes = len(stateBytes)
	m.Origin.Validators = st.NumValidators()
	m.Origin.Blinded = blk.IsBlinded()
	m.Origin.Justified = uint64(st.CurrentJustifiedCheckpoint().Epoch)
	m.Origin.Finalized = uint64(st.FinalizedCheckpoint().Epoch)
	hdr := st.LatestBlockHeader()
	hdr.StateRoot = stateRoot[:]
	hr, err := hdr.HashTreeRoot()
	must(err)
	m.Origin.BlockHeader = fmt.Sprintf("%#x", hr)
	if hr != root {
		fatal("latest block header root %#x != origin root %#x", hr, root)
	}

	prevRoot := root
	prevSlot := uint64(st.Slot())
	slot := prevSlot + 1
	for len(m.Blocks) < *count {
		if slot > prevSlot+64 {
			fatal("no canonical child found within 64 slots after slot %d", prevSlot)
		}
		roots, ok := blocksBySlot[slot]
		if !ok {
			slot++
			continue
		}
		var chosen interfaces.ReadOnlySignedBeaconBlock
		var chosenRoot [32]byte
		for _, rh := range roots {
			b, _ := hex.DecodeString(rh[2:])
			r := bytesutil.ToBytes32(b)
			cand, err := store.Block(ctx, r)
			must(err)
			if cand == nil || cand.IsNil() {
				continue
			}
			if cand.Block().ParentRoot() == prevRoot {
				chosen, chosenRoot = cand, r
				break
			}
		}
		if chosen == nil {
			// a slot whose block(s) are not children of our chain: treat as skipped
			slot++
			continue
		}
		be := blockEntry{Index: len(m.Blocks), Slot: slot, Epoch: uint64(slots.ToEpoch(primitives.Slot(slot))),
			Root: fmt.Sprintf("%#x", chosenRoot), ParentRoot: fmt.Sprintf("%#x", chosen.Block().ParentRoot()),
			StateRoot: fmt.Sprintf("%#x", chosen.Block().StateRoot()), Fork: version.String(chosen.Version()),
			Blinded: chosen.IsBlinded(), SkippedSlotsSince: int(slot - prevSlot - 1)}
		be.File = fmt.Sprintf("blocks/%08d-%s.ssz", slot, be.Root[2:10])
		body := chosen.Block().Body()
		be.Attestations = len(body.Attestations())
		be.Deposits = len(body.Deposits())
		be.VoluntaryExits = len(body.VoluntaryExits())
		be.AttesterSlashings = len(body.AttesterSlashings())
		be.ProposerSlashings = len(body.ProposerSlashings())
		if sa, err := body.SyncAggregate(); err == nil && sa != nil {
			be.SyncBits = int(sa.SyncCommitteeBits.Count())
		}
		if kc, err := body.BlobKzgCommitments(); err == nil {
			be.BlobCommitments = len(kc)
		}
		if ch, err := body.BLSToExecutionChanges(); err == nil {
			be.BLSChanges = len(ch)
		}
		if ex, err := body.Execution(); err == nil && ex != nil {
			if txs, err := ex.Transactions(); err == nil {
				be.Transactions = len(txs)
			}
		}
		enc, err := chosen.MarshalSSZ()
		must(err)
		be.SizeBytes = len(enc)
		must(os.WriteFile(filepath.Join(*out, be.File), enc, 0o644))
		m.Blocks = append(m.Blocks, be)
		prevRoot, prevSlot = chosenRoot, slot
		slot++
	}
	mb, err := json.MarshalIndent(m, "", "  ")
	must(err)
	must(os.WriteFile(filepath.Join(*out, "manifest.json"), mb, 0o644))
	fmt.Printf("extracted origin slot=%d root=%s fork=%s validators=%d state_bytes=%d blocks=%d first_slot=%d last_slot=%d\n",
		m.Origin.Slot, m.Origin.Root, m.Origin.Fork, m.Origin.Validators, m.Origin.StateBytes, len(m.Blocks), m.Blocks[0].Slot, m.Blocks[len(m.Blocks)-1].Slot)
}

func fetchRaw(api, root string) ([]byte, error) {
	req, err := http.NewRequest(http.MethodGet, api+"/eth/v2/beacon/blocks/"+root, nil)
	if err != nil {
		return nil, err
	}
	req.Header.Set("Accept", "application/octet-stream")
	client := &http.Client{Timeout: 120 * time.Second}
	var lastErr error
	for attempt := 0; attempt < 5; attempt++ {
		resp, err := client.Do(req)
		if err != nil {
			lastErr = err
		} else {
			body, rerr := io.ReadAll(resp.Body)
			resp.Body.Close()
			if rerr != nil {
				lastErr = rerr
			} else if resp.StatusCode != http.StatusOK {
				lastErr = fmt.Errorf("http %d: %.200s", resp.StatusCode, string(body))
			} else {
				return body, nil
			}
		}
		time.Sleep(time.Duration(2<<attempt) * time.Second)
	}
	return nil, lastErr
}

// fetchFullBlock returns the SSZ encoding of the full signed block. Servers that
// honour Accept: application/octet-stream return SSZ directly; servers that
// answer with JSON (e.g. publicnode) are handled by decoding the JSON through
// Prysm's own API structs and re-encoding to SSZ. In both cases the caller
// verifies the hash tree root against the root recorded from the database.
func fetchFullBlock(api, root string) ([]byte, string, error) {
	raw, err := fetchRaw(api, root)
	if err != nil {
		return nil, "", err
	}
	if len(raw) > 0 && raw[0] != '{' {
		return raw, "ssz", nil
	}
	var resp structs.GetBlockV2Response
	if err := json.Unmarshal(raw, &resp); err != nil {
		return nil, "", err
	}
	if resp.Data == nil {
		return nil, "", fmt.Errorf("json response without data")
	}
	var proto any
	switch resp.Version {
	case "fulu":
		msg := &structs.BeaconBlockElectra{}
		if err := json.Unmarshal(resp.Data.Message, msg); err != nil {
			return nil, "", err
		}
		proto, err = (&structs.SignedBeaconBlockFulu{Message: msg, Signature: resp.Data.Signature}).ToConsensus()
	case "electra":
		msg := &structs.BeaconBlockElectra{}
		if err := json.Unmarshal(resp.Data.Message, msg); err != nil {
			return nil, "", err
		}
		proto, err = (&structs.SignedBeaconBlockElectra{Message: msg, Signature: resp.Data.Signature}).ToConsensus()
	default:
		return nil, "", fmt.Errorf("unsupported json block version %q", resp.Version)
	}
	if err != nil {
		return nil, "", err
	}
	blk, err := consensusblocks.NewSignedBeaconBlock(proto)
	if err != nil {
		return nil, "", err
	}
	enc, err := blk.MarshalSSZ()
	return enc, "json->ssz", err
}

func fullify(args []string) {
	fs := flag.NewFlagSet("fullify", flag.ExitOnError)
	in := fs.String("in", "", "extracted input directory (manifest.json)")
	api := fs.String("api", "https://ethereum-beacon-api.publicnode.com", "beacon API base URL")
	workers := fs.Int("workers", 6, "concurrent downloads")
	_ = fs.Parse(args)
	if *in == "" {
		fatal("--in required")
	}
	mb, err := os.ReadFile(filepath.Join(*in, "manifest.json"))
	must(err)
	var m manifest
	must(json.Unmarshal(mb, &m))
	stateBytes, err := os.ReadFile(filepath.Join(*in, m.Origin.StateFile))
	must(err)
	cf, err := detect.FromState(stateBytes)
	must(err)
	type job struct {
		file, root string
		blinded    bool
	}
	type result struct {
		full interfaces.SignedBeaconBlock
		size int
		enc  string
		ok   bool
	}
	replace := func(j job) result {
		if !j.blinded {
			return result{}
		}
		raw, enc, err := fetchFullBlock(*api, j.root)
		must(err)
		full, err := cf.UnmarshalBeaconBlock(raw)
		must(err)
		if full.IsBlinded() {
			fatal("API returned a blinded block for %s", j.root)
		}
		got, err := full.Block().HashTreeRoot()
		must(err)
		if fmt.Sprintf("%#x", got) != j.root {
			fatal("full block root %#x != expected %s", got, j.root)
		}
		must(os.WriteFile(filepath.Join(*in, j.file), raw, 0o644))
		return result{full: full, size: len(raw), enc: enc, ok: true}
	}
	if r := replace(job{m.Origin.BlockFile, m.Origin.Root, m.Origin.Blinded}); r.ok {
		m.Origin.Blinded = false
		m.Origin.Source = *api + " (" + r.enc + ")"
		fmt.Printf("origin block %s fetched (%d bytes, %s)\n", m.Origin.Root, r.size, r.enc)
	}
	results := make([]result, len(m.Blocks))
	sem := make(chan struct{}, max(1, *workers))
	var wg sync.WaitGroup
	for i := range m.Blocks {
		wg.Add(1)
		go func(i int) {
			defer wg.Done()
			sem <- struct{}{}
			defer func() { <-sem }()
			results[i] = replace(job{m.Blocks[i].File, m.Blocks[i].Root, m.Blocks[i].Blinded})
		}(i)
	}
	wg.Wait()
	fetched := 0
	for i := range m.Blocks {
		r := results[i]
		if !r.ok {
			continue
		}
		be := &m.Blocks[i]
		be.Blinded = false
		be.SizeBytes = r.size
		if ex, err := r.full.Block().Body().Execution(); err == nil && ex != nil {
			if txs, err := ex.Transactions(); err == nil {
				be.Transactions = len(txs)
			}
			if tr, err := ex.TransactionsRoot(); err == nil {
				be.TransactionsRoot = fmt.Sprintf("%#x", tr)
			}
		}
		fetched++
	}
	m.BlockSource = *api
	out, err := json.MarshalIndent(m, "", "  ")
	must(err)
	must(os.WriteFile(filepath.Join(*in, "manifest.json"), out, 0o644))
	fmt.Printf("fullify done: %d blocks replaced by full blocks from %s\n", fetched, *api)
}

func must(err error) {
	if err != nil {
		fatal("%v", err)
	}
}

func fatal(format string, a ...any) {
	fmt.Fprintf(os.Stderr, "replay-extract: "+format+"\n", a...)
	os.Exit(1)
}
