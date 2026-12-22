# Block-import replay with the key aggregation timed

This experiment splits the difference in block-import time between the two backends into the signature-verification
calls and the BLS operations outside them (chiefly public-key aggregation). It is a separate set of runs from those of
Table 7 (`../i3-*`), on the reference host (Intel i3-1005G1), with the same window of mainnet blocks, harness and
protocol: 32 warm-up blocks, 128 measured blocks, a tampered copy of block index 64, five repetitions per run,
`GOMAXPROCS=4`, BLS tracer on.

## Configurations

| Label | `PRYSM_BLS_BACKEND` | `PRYSM_BLS_EXP_AUX_BLST` | Verification calls | Aggregation and signature decoding |
|---|---|---|---|---|
| `blst` | `blst` | unset (the loop passes `0`) | `blst` | `blst` |
| `opt` | `opt` | unset (the loop passes `0`) | AVXPoS | AVXPoS |
| `aux` | `opt` | `1` | AVXPoS | `blst` |

Each configuration has two runs (`-a`, `-b`) in the order `blst-a opt-a aux-a aux-b opt-b blst-b`, 1,280 measured
blocks per configuration. All runs accept every measured block with the expected post-state root and reject the
tampered blocks (`analysis/summary.md`).

## The patch

`code/harnesses/replay/patches/0006-aux-bls-events.patch` is experiment instrumentation and is not part of the released
backend. It adds the trace event kind `bls_aux`, emitted only while the BLS tracer is on, which times each call of
`AggregatePublicKeys`, `PublicKey.Aggregate`, `AggregateMultiplePubkeys`, `SignatureFromBytes` (decoding with the
subgroup check), `AggregateCompressedSignatures`, `MultipleSignaturesFromBytes` and `AggregateSignatures`. In the
replayed blocks only `AggregatePublicKeys` (event `aggregate_public_keys`) and `SignatureFromBytes`
(`signature_from_bytes`) occur. With `PRYSM_BLS_EXP_AUX_BLST=1` the AVXPoS paths for point aggregation, for the
decompression of public keys that miss the cache and for the signature subgroup check are switched off, so that `blst`
does this work, while verification stays on AVXPoS. The events of the `aux` runs still carry `backend=opt`.

The runs used a Prysm tree taken before the opt-in worker calibration was added to the bridge. The files the patch
modifies are identical to those in `code/library`, and the native library archive is the one the paper's other
measurements use (SHA-256 in `environment.txt`).

## Attribution of events to blocks

`code/harnesses/replay/src/replay_decomp.py` takes the measured, untampered block records of `records.jsonl`. A trace
event of kind `bls_api` (verification calls) or `bls_aux` starts at `time_unix_ns - duration_ns`; it is attributed to
the block whose window `[start_unix_ns, end_unix_ns]` contains that start, as in `analyze_replay.py`. Events that
start outside every such window (warm-up, tampered copies, between blocks) are not counted. For each block the
durations of its events are added up per kind, so calls that overlap in time are each counted in full. The repetitions
and both runs of a configuration are pooled, and means are taken over blocks. The difference in mean import time
between two configurations is then the sum of the differences for `bls_api` and `bls_aux` and a remainder.

## Where the paper's numbers come from

All are in `decomp/decomp.md`, section "all blocks", and are means unless marked as medians (unrounded values in `decomp/decomp.json`, `pooled.all`).

| Paper (ms per block) | `decomp.md` |
|---|---|
| Mean import time fell by 13.81, `blst` to AVXPoS | "blst - opt, means: import 13.81" |
| verification calls took 2.95 less | same line, "verification APIs 2.95" |
| aggregation took 11.15 less, 28.91 against 17.76 | "Other BLS operations ... by API": `aggregate_public_keys`, `blst` 28.91, `opt` 17.76 |
| the rest of import took 0.29 more | 13.81 - 2.95 - 11.15. The line's "remainder -0.37" also subtracts signature decoding (`signature_from_bytes`, 0.28 against 0.20) |
| the third configuration was slower than AVXPoS by 10.03 on average | "aux - opt, means: import 10.03" |
| and by 9.0 at the median, where `blst` was 11.4 slower | same line, "p50 import 9.02"; table, "import p50" 110.9 (`blst`) and 99.5 (`opt`) |

## Files

- `runs/<label>/`: `records.jsonl` (one record per block and repetition), `trace.jsonl`, `run.env`, `test.log`,
  `node.log`.
- `analysis/`: output of `analyze_replay.py`; `decomp/`: output of `replay_decomp.py`.
- `environment.txt`: checksums, run order, host state and the commands.

Host paths and the host name in these files are replaced by `$WORK/...` and `i3-host`.

## Reproducing

The decomposition alone, from the repository root:

```sh
R=results/block-import-replay/decomposition/runs
python3 -I code/harnesses/replay/src/replay_decomp.py /tmp/decomp \
  $(for l in blst-a opt-a aux-a aux-b opt-b blst-b; do echo $l=$R/$l; done)
```

New runs need the replay inputs (`code/harnesses/replay/inputs-manifest.json`) under
`$WORK/replay-harness/build-replay/inputs/window` and the files of `code/harnesses/replay/src` in
`$WORK/replay-harness/src`.

1. `bash $WORK/replay-harness/src/i3_prepare.sh` copies `code/library` (`$LIBRARY`) to
   `$WORK/replay-harness/build-replay/avxpos4`, adds the replay hooks and harness, and builds.
2. Apply the patch to that copy and build again (`CODE` is the repository's `code` directory):

   ```sh
   W=$WORK/replay-harness/build-replay
   patch -d $W/avxpos4 -p3 < $CODE/harnesses/replay/patches/0006-aux-bls-events.patch
   python3 $WORK/replay-harness/src/build_replay.py --avxpos4 $W/avxpos4 --output-dir $W/build
   ```

3. Run the six runs with `run_replay.sh BACKEND 5 128 64 LABEL` (five repetitions, 128 blocks, tampered index 64),
   then `analyze_replay.py` and `replay_decomp.py`; the exact loop, with its environment variables, is at the end of
   `environment.txt`.
