## S:opt-native-default-n1: native stages per VMS call (mode=native, calls=1750, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 1.00 | 37.6 | 4.9% |
| subgroup check (G2 signatures) | acc | 1.00 | 29.4 | 3.8% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 1.00 | 111.9 | 14.5% |
| hash point normalization (batch to affine) | acc | 1.00 | 4.4 | 0.6% |
| scalar mult G2 signatures (+ lane sum) | acc | 1.00 | 44.6 | 5.8% |
| scalar mult G1 keys | acc | 1.00 | 25.3 | 3.3% |
| G1 normalization (batch to affine) | acc | 1.00 | 3.6 | 0.5% |
| Miller loops (range terms) | acc | 1.00 | 137.4 | 17.8% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 134.5 | 17.4% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 237.5 | 30.8% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 1.00 | 0.0 | 0.0% |
| context merge (blst_pairing_merge) | none | 0.00 | 0.0 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 1.00 | 0.4 | 0.0% |
| final-verify glue | derived | 1.00 | 4.3 | 0.6% |
| commit total (outer) | derived | 1.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 1.00 | 394.6 | 51.2% |
| native total (entry points + top-level calls outside them) | - | - | 771.0 | 100% |

items per range call: 1.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 0.2 |
| range phase (first range start -> last range end; parallel workers) | 394.6 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 1.1 |
| final verify | 376.3 |
| native window total | 772.3 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 4.2 |
| benchmark wall ns/op (this instrumented run) | 776.5 |

## S:opt-native-default-n8: native stages per VMS call (mode=native, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 4.00 | 299.9 | 6.7% |
| subgroup check (G2 signatures) | acc | 4.00 | 303.0 | 6.7% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 4.00 | 1069.1 | 23.7% |
| hash point normalization (batch to affine) | acc | 4.00 | 37.6 | 0.8% |
| scalar mult G2 signatures (+ lane sum) | acc | 4.00 | 481.0 | 10.7% |
| scalar mult G1 keys | acc | 4.00 | 282.7 | 6.3% |
| G1 normalization (batch to affine) | acc | 4.00 | 26.5 | 0.6% |
| Miller loops (range terms) | acc | 4.00 | 1598.9 | 35.5% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.3 | 3.0% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.4 | 5.3% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 19.7 | 0.4% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 3.3 | 0.1% |
| final-verify glue | derived | 1.00 | 5.4 | 0.1% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 4102.1 | 91.1% |
| native total (entry points + top-level calls outside them) | - | - | 4503.2 | 100% |

items per range call: 2.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.2 |
| range phase (first range start -> last range end; parallel workers) | 1084.9 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 25.7 |
| final verify | 381.1 |
| native window total | 1496.9 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 10.9 |
| benchmark wall ns/op (this instrumented run) | 1507.8 |

## S:opt-native-default-n32: native stages per VMS call (mode=native, calls=350, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 4.00 | 513.5 | 4.2% |
| subgroup check (G2 signatures) | acc | 4.00 | 895.9 | 7.3% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 4.00 | 3240.3 | 26.5% |
| hash point normalization (batch to affine) | acc | 4.00 | 72.1 | 0.6% |
| scalar mult G2 signatures (+ lane sum) | acc | 4.00 | 1449.3 | 11.8% |
| scalar mult G1 keys | acc | 4.00 | 527.2 | 4.3% |
| G1 normalization (batch to affine) | acc | 4.00 | 40.0 | 0.3% |
| Miller loops (range terms) | acc | 4.00 | 5094.7 | 41.6% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.3 | 1.1% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.7 | 2.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 19.4 | 0.2% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 3.0 | 0.0% |
| final-verify glue | derived | 1.00 | 5.5 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 11836.0 | 96.7% |
| native total (entry points + top-level calls outside them) | - | - | 12237.1 | 100% |

items per range call: 8.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.5 |
| range phase (first range start -> last range end; parallel workers) | 3032.4 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 26.2 |
| final verify | 381.5 |
| native window total | 3445.5 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 30.8 |
| benchmark wall ns/op (this instrumented run) | 3476.3 |

## S:opt-native-default-n1000: native stages per VMS call (mode=native, calls=21, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 125.00 | 17550.9 | 5.4% |
| subgroup check (G2 signatures) | acc | 125.00 | 27214.2 | 8.3% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 125.00 | 100112.3 | 30.6% |
| hash point normalization (batch to affine) | acc | 16.00 | 1548.3 | 0.5% |
| scalar mult G2 signatures (+ lane sum) | acc | 125.00 | 44632.2 | 13.6% |
| scalar mult G1 keys | acc | 125.00 | 17463.5 | 5.3% |
| G1 normalization (batch to affine) | acc | 16.00 | 624.9 | 0.2% |
| Miller loops (range terms) | acc | 16.00 | 117178.5 | 35.8% |
| GT accumulation into context | acc | 12.00 | 48.6 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 141.2 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 245.5 | 0.1% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.3 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 18.8 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 552.9 | 0.2% |
| final-verify glue | derived | 1.00 | 5.6 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.2 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 326926.3 | 99.9% |
| native total (entry points + top-level calls outside them) | - | - | 327338.3 | 100% |

items per range call: 250.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 8.2 |
| range phase (first range start -> last range end; parallel workers) | 84639.0 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 34.2 |
| final verify | 392.5 |
| native window total | 85073.9 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 801.9 |
| benchmark wall ns/op (this instrumented run) | 85875.8 |

## S:opt-width1-default-n8: native stages per VMS call (mode=width1, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 8.00 | 472.0 | 7.7% |
| subgroup check (G2 signatures) | acc | 8.00 | 460.0 | 7.5% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 8.00 | 1673.5 | 27.2% |
| hash point normalization (batch to affine) | acc | 8.00 | 60.8 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 8.00 | 694.2 | 11.3% |
| scalar mult G1 keys | acc | 8.00 | 423.9 | 6.9% |
| G1 normalization (batch to affine) | acc | 8.00 | 47.8 | 0.8% |
| Miller loops (range terms) | acc | 8.00 | 1888.0 | 30.7% |
| GT accumulation into context | acc | 4.00 | 13.5 | 0.2% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.5 | 2.2% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.6 | 3.9% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 18.1 | 0.3% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 21.7 | 0.4% |
| final-verify glue | derived | 1.00 | 5.2 | 0.1% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 5755.5 | 93.5% |
| native total (entry points + top-level calls outside them) | - | - | 6155.3 | 100% |

items per range call: 2.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.6 |
| range phase (first range start -> last range end; parallel workers) | 1512.5 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 25.8 |
| final verify | 381.4 |
| native window total | 1925.3 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 12.0 |
| benchmark wall ns/op (this instrumented run) | 1937.3 |

## S:opt-width1-default-n32: native stages per VMS call (mode=width1, calls=350, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 32.00 | 1934.6 | 8.2% |
| subgroup check (G2 signatures) | acc | 32.00 | 1884.9 | 8.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 32.00 | 6730.3 | 28.5% |
| hash point normalization (batch to affine) | acc | 32.00 | 241.2 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 32.00 | 2778.1 | 11.8% |
| scalar mult G1 keys | acc | 32.00 | 1685.1 | 7.1% |
| G1 normalization (batch to affine) | acc | 32.00 | 196.1 | 0.8% |
| Miller loops (range terms) | acc | 32.00 | 7538.7 | 31.9% |
| GT accumulation into context | acc | 28.00 | 98.4 | 0.4% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 137.2 | 0.6% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 240.4 | 1.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 18.5 | 0.1% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 129.9 | 0.5% |
| final-verify glue | derived | 1.00 | 5.3 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 23217.3 | 98.3% |
| native total (entry points + top-level calls outside them) | - | - | 23618.9 | 100% |

items per range call: 8.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.4 |
| range phase (first range start -> last range end; parallel workers) | 5951.8 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 26.4 |
| final verify | 382.9 |
| native window total | 6366.5 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 57.6 |
| benchmark wall ns/op (this instrumented run) | 6424.1 |

## S:opt-width1-default-n1000: native stages per VMS call (mode=width1, calls=14, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 1000.00 | 59133.5 | 7.8% |
| subgroup check (G2 signatures) | acc | 1000.00 | 59194.4 | 7.8% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 1000.00 | 239912.2 | 31.8% |
| hash point normalization (batch to affine) | acc | 1000.00 | 7553.0 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 1000.00 | 91267.6 | 12.1% |
| scalar mult G1 keys | acc | 1000.00 | 51967.2 | 6.9% |
| G1 normalization (batch to affine) | acc | 1000.00 | 5783.4 | 0.8% |
| Miller loops (range terms) | acc | 1000.00 | 230867.7 | 30.6% |
| GT accumulation into context | acc | 996.00 | 3548.0 | 0.5% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 139.2 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 242.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.4 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 16.2 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 4679.5 | 0.6% |
| final-verify glue | derived | 1.00 | 4.8 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.2 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 753906.5 | 99.9% |
| native total (entry points + top-level calls outside them) | - | - | 754309.2 | 100% |

items per range call: 250.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 9.7 |
| range phase (first range start -> last range end; parallel workers) | 195783.3 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 33.2 |
| final verify | 386.0 |
| native window total | 196212.2 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 854.7 |
| benchmark wall ns/op (this instrumented run) | 197066.9 |

## S:opt-native-Z32-n8: native stages per VMS call (mode=native, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 8.00 | 480.1 | 7.8% |
| subgroup check (G2 signatures) | acc | 8.00 | 463.0 | 7.5% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 8.00 | 1675.2 | 27.1% |
| hash point normalization (batch to affine) | acc | 8.00 | 60.3 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 8.00 | 704.0 | 11.4% |
| scalar mult G1 keys | acc | 8.00 | 420.3 | 6.8% |
| G1 normalization (batch to affine) | acc | 8.00 | 47.6 | 0.8% |
| Miller loops (range terms) | acc | 8.00 | 1907.1 | 30.8% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 137.4 | 2.2% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.9 | 3.9% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 9.00 | 0.2 | 0.0% |
| context merge (blst_pairing_merge) | none | 8.00 | 37.9 | 0.6% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 8.00 | 5.3 | 0.1% |
| final-verify glue | derived | 1.00 | 5.1 | 0.1% |
| commit total (outer) | derived | 10.00 | 0.2 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 8.00 | 5762.8 | 93.2% |
| native total (entry points + top-level calls outside them) | - | - | 6183.6 | 100% |

items per range call: 1.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 7.0 |
| range phase (first range start -> last range end; parallel workers) | 1506.4 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 42.5 |
| final verify | 382.5 |
| native window total | 1938.4 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 11.4 |
| benchmark wall ns/op (this instrumented run) | 1949.8 |

## S:opt-native-Z32-n32: native stages per VMS call (mode=native, calls=350, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 32.00 | 1938.1 | 8.2% |
| subgroup check (G2 signatures) | acc | 32.00 | 1866.0 | 7.9% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 32.00 | 6697.6 | 28.4% |
| hash point normalization (batch to affine) | acc | 32.00 | 241.1 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 32.00 | 2808.0 | 11.9% |
| scalar mult G1 keys | acc | 32.00 | 1694.0 | 7.2% |
| G1 normalization (batch to affine) | acc | 32.00 | 190.3 | 0.8% |
| Miller loops (range terms) | acc | 32.00 | 7574.0 | 32.1% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.4 | 0.6% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 240.1 | 1.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 33.00 | 0.4 | 0.0% |
| context merge (blst_pairing_merge) | none | 32.00 | 202.1 | 0.9% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 32.00 | 19.2 | 0.1% |
| final-verify glue | derived | 1.00 | 5.4 | 0.0% |
| commit total (outer) | derived | 34.00 | 0.7 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 32.00 | 23028.4 | 97.5% |
| native total (entry points + top-level calls outside them) | - | - | 23613.6 | 100% |

items per range call: 1.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 14.0 |
| range phase (first range start -> last range end; parallel workers) | 5873.7 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 137.5 |
| final verify | 382.0 |
| native window total | 6407.2 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 29.5 |
| benchmark wall ns/op (this instrumented run) | 6436.7 |

## S:opt-blst-default-n8: native stages per VMS call (mode=blst, calls=350, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 8.00 | 437.9 | 4.2% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 8.00 | 5759.5 | 55.5% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 706.2 | 6.8% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 6.00 | 3451.7 | 33.3% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 17.2 | 0.2% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 1.0 | 0.0% |
| final-verify glue | derived | 1.00 | 0.1 | 0.0% |
| commit total (outer) | derived | 6.00 | 3452.0 | 33.3% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 6198.4 | 59.7% |
| native total (entry points + top-level calls outside them) | - | - | 10374.0 | 100% |

items per range call: 2.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 4.6 |
| range phase (first range start -> last range end; parallel workers) | 1633.3 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 889.3 |
| final verify | 706.3 |
| native window total | 3233.5 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 10.7 |
| benchmark wall ns/op (this instrumented run) | 3244.2 |

## S:opt-blst-default-n32: native stages per VMS call (mode=blst, calls=175, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 32.00 | 1774.4 | 4.8% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 32.00 | 34768.4 | 93.3% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 708.7 | 1.9% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 6.00 | 0.1 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 19.8 | 0.1% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 3.4 | 0.0% |
| final-verify glue | derived | 1.00 | 0.1 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.4 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 36546.2 | 98.0% |
| native total (entry points + top-level calls outside them) | - | - | 37275.2 | 100% |

items per range call: 8.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 4.7 |
| range phase (first range start -> last range end; parallel workers) | 9425.9 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 27.9 |
| final verify | 708.7 |
| native window total | 10167.3 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 29.9 |
| benchmark wall ns/op (this instrumented run) | 10197.1 |

## S:blst-native-default-n1: native stages per VMS call (mode=native, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 1.00 | 36.2 | 2.5% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 1.00 | 416.1 | 28.6% |
| blst backend: commit (Miller of buffered pairs) | none | 1.00 | 298.4 | 20.5% |
| blst backend: final verify | none | 1.00 | 703.0 | 48.4% |
| context init (blst_pairing_init; malloc not included) | none | 1.00 | 0.0 | 0.0% |
| context merge (blst_pairing_merge) | none | 0.00 | 0.0 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 1453.8 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n32: native stages per VMS call (mode=native, calls=175, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 32.00 | 1499.2 | 5.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 32.00 | 27431.0 | 92.2% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 112.6 | 0.4% |
| blst backend: final verify | none | 1.00 | 703.0 | 2.4% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 9.9 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 29755.8 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n1000: native stages per VMS call (mode=native, calls=11, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 1000.00 | 47254.3 | 5.1% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 1000.00 | 873610.2 | 94.5% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 3099.9 | 0.3% |
| blst backend: final verify | none | 1.00 | 702.2 | 0.1% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 11.9 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 924678.5 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:opt-native-default-n3: native stages per VMS call (mode=native, calls=1400, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 3.00 | 144.4 | 6.6% |
| subgroup check (G2 signatures) | acc | 3.00 | 137.8 | 6.3% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 3.00 | 535.9 | 24.5% |
| hash point normalization (batch to affine) | acc | 3.00 | 20.9 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 3.00 | 214.2 | 9.8% |
| scalar mult G1 keys | acc | 3.00 | 142.1 | 6.5% |
| G1 normalization (batch to affine) | acc | 3.00 | 15.7 | 0.7% |
| Miller loops (range terms) | acc | 3.00 | 581.7 | 26.6% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 135.4 | 6.2% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 241.1 | 11.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 4.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 3.00 | 10.3 | 0.5% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 3.00 | 2.2 | 0.1% |
| final-verify glue | derived | 1.00 | 4.7 | 0.2% |
| commit total (outer) | derived | 5.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 3.00 | 1795.0 | 82.1% |
| native total (entry points + top-level calls outside them) | - | - | 2186.7 | 100% |

items per range call: 1.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 4.7 |
| range phase (first range start -> last range end; parallel workers) | 740.0 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 18.7 |
| final verify | 381.3 |
| native window total | 1144.7 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 6.6 |
| benchmark wall ns/op (this instrumented run) | 1151.3 |

## S:opt-native-default-n4: native stages per VMS call (mode=native, calls=1400, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 4.00 | 230.9 | 7.1% |
| subgroup check (G2 signatures) | acc | 4.00 | 228.6 | 7.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 4.00 | 840.6 | 25.8% |
| hash point normalization (batch to affine) | acc | 4.00 | 30.8 | 0.9% |
| scalar mult G2 signatures (+ lane sum) | acc | 4.00 | 351.4 | 10.8% |
| scalar mult G1 keys | acc | 4.00 | 211.7 | 6.5% |
| G1 normalization (batch to affine) | acc | 4.00 | 23.8 | 0.7% |
| Miller loops (range terms) | acc | 4.00 | 943.1 | 28.9% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.7 | 4.2% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.3 | 7.3% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 17.9 | 0.5% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 2.9 | 0.1% |
| final-verify glue | derived | 1.00 | 5.2 | 0.2% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 2863.8 | 87.8% |
| native total (entry points + top-level calls outside them) | - | - | 3263.1 | 100% |

items per range call: 1.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.3 |
| range phase (first range start -> last range end; parallel workers) | 774.9 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 24.7 |
| final verify | 381.2 |
| native window total | 1186.1 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 8.2 |
| benchmark wall ns/op (this instrumented run) | 1194.3 |

## S:opt-native-default-n6: native stages per VMS call (mode=native, calls=1050, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 3.00 | 212.7 | 7.0% |
| subgroup check (G2 signatures) | acc | 3.00 | 194.3 | 6.4% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 3.00 | 722.8 | 23.6% |
| hash point normalization (batch to affine) | acc | 3.00 | 25.6 | 0.8% |
| scalar mult G2 signatures (+ lane sum) | acc | 3.00 | 300.7 | 9.8% |
| scalar mult G1 keys | acc | 3.00 | 198.8 | 6.5% |
| G1 normalization (batch to affine) | acc | 3.00 | 17.6 | 0.6% |
| Miller loops (range terms) | acc | 3.00 | 994.7 | 32.5% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 134.8 | 4.4% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 238.7 | 7.8% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 4.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 3.00 | 10.2 | 0.3% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 3.00 | 2.6 | 0.1% |
| final-verify glue | derived | 1.00 | 4.7 | 0.2% |
| commit total (outer) | derived | 5.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 3.00 | 2669.7 | 87.3% |
| native total (entry points + top-level calls outside them) | - | - | 3058.4 | 100% |

items per range call: 2.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 4.9 |
| range phase (first range start -> last range end; parallel workers) | 1096.0 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 17.6 |
| final verify | 378.3 |
| native window total | 1496.8 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 7.7 |
| benchmark wall ns/op (this instrumented run) | 1504.6 |

## S:opt-native-default-n16: native stages per VMS call (mode=native, calls=700, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 4.00 | 323.1 | 4.5% |
| subgroup check (G2 signatures) | acc | 4.00 | 483.8 | 6.7% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 4.00 | 1850.2 | 25.6% |
| hash point normalization (batch to affine) | acc | 4.00 | 49.1 | 0.7% |
| scalar mult G2 signatures (+ lane sum) | acc | 4.00 | 809.5 | 11.2% |
| scalar mult G1 keys | acc | 4.00 | 407.5 | 5.6% |
| G1 normalization (batch to affine) | acc | 4.00 | 31.4 | 0.4% |
| Miller loops (range terms) | acc | 4.00 | 2877.5 | 39.8% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.1 | 1.9% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.6 | 3.3% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 19.3 | 0.3% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 3.3 | 0.0% |
| final-verify glue | derived | 1.00 | 5.4 | 0.1% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 6835.3 | 94.5% |
| native total (entry points + top-level calls outside them) | - | - | 7236.1 | 100% |

items per range call: 4.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.2 |
| range phase (first range start -> last range end; parallel workers) | 1790.5 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 26.2 |
| final verify | 381.2 |
| native window total | 2203.0 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 17.9 |
| benchmark wall ns/op (this instrumented run) | 2221.0 |

## S:opt-native-default-n128: native stages per VMS call (mode=native, calls=140, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 16.00 | 2176.2 | 5.0% |
| subgroup check (G2 signatures) | acc | 16.00 | 3534.4 | 8.2% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 16.00 | 12914.6 | 29.8% |
| hash point normalization (batch to affine) | acc | 4.00 | 209.3 | 0.5% |
| scalar mult G2 signatures (+ lane sum) | acc | 16.00 | 5764.8 | 13.3% |
| scalar mult G1 keys | acc | 16.00 | 2153.7 | 5.0% |
| G1 normalization (batch to affine) | acc | 4.00 | 90.8 | 0.2% |
| Miller loops (range terms) | acc | 4.00 | 16040.5 | 37.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 137.9 | 0.3% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 241.2 | 0.6% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 20.3 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 57.1 | 0.1% |
| final-verify glue | derived | 1.00 | 5.6 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.2 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 42941.3 | 99.1% |
| native total (entry points + top-level calls outside them) | - | - | 43346.6 | 100% |

items per range call: 32.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.6 |
| range phase (first range start -> last range end; parallel workers) | 11085.8 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 29.2 |
| final verify | 384.8 |
| native window total | 11505.3 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 109.3 |
| benchmark wall ns/op (this instrumented run) | 11614.6 |

## S:opt-width1-default-n16: native stages per VMS call (mode=width1, calls=525, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 16.00 | 962.3 | 8.0% |
| subgroup check (G2 signatures) | acc | 16.00 | 927.2 | 7.7% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 16.00 | 3346.3 | 28.0% |
| hash point normalization (batch to affine) | acc | 16.00 | 120.8 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 16.00 | 1386.5 | 11.6% |
| scalar mult G1 keys | acc | 16.00 | 847.6 | 7.1% |
| G1 normalization (batch to affine) | acc | 16.00 | 95.6 | 0.8% |
| Miller loops (range terms) | acc | 16.00 | 3778.6 | 31.6% |
| GT accumulation into context | acc | 12.00 | 42.2 | 0.4% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.4 | 1.1% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.3 | 2.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 18.2 | 0.2% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 57.6 | 0.5% |
| final-verify glue | derived | 1.00 | 5.2 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 11564.6 | 96.7% |
| native total (entry points + top-level calls outside them) | - | - | 11964.1 | 100% |

items per range call: 4.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.4 |
| range phase (first range start -> last range end; parallel workers) | 2965.1 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 25.6 |
| final verify | 380.9 |
| native window total | 3377.1 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 26.7 |
| benchmark wall ns/op (this instrumented run) | 3403.8 |

## S:opt-width1-default-n128: native stages per VMS call (mode=width1, calls=70, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 128.00 | 7769.8 | 8.2% |
| subgroup check (G2 signatures) | acc | 128.00 | 7732.0 | 8.1% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 128.00 | 28676.9 | 30.2% |
| hash point normalization (batch to affine) | acc | 128.00 | 960.4 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 128.00 | 11297.6 | 11.9% |
| scalar mult G1 keys | acc | 128.00 | 6701.9 | 7.1% |
| G1 normalization (batch to affine) | acc | 128.00 | 743.5 | 0.8% |
| Miller loops (range terms) | acc | 128.00 | 29612.2 | 31.2% |
| GT accumulation into context | acc | 124.00 | 434.0 | 0.5% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 139.7 | 0.1% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 243.1 | 0.3% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 16.9 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 571.5 | 0.6% |
| final-verify glue | derived | 1.00 | 4.9 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.2 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 94499.9 | 99.6% |
| native total (entry points + top-level calls outside them) | - | - | 94905.0 | 100% |

items per range call: 32.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.4 |
| range phase (first range start -> last range end; parallel workers) | 24757.9 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 32.7 |
| final verify | 387.8 |
| native window total | 25183.8 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 91.1 |
| benchmark wall ns/op (this instrumented run) | 25274.8 |

## S:blst-native-default-n3: native stages per VMS call (mode=native, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 3.00 | 123.7 | 3.1% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 3.00 | 1850.5 | 46.0% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 1332.7 | 33.1% |
| blst backend: final verify | none | 1.00 | 703.2 | 17.5% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 13.3 | 0.3% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 4023.5 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n4: native stages per VMS call (mode=native, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 4.00 | 178.2 | 3.8% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 4.00 | 2281.9 | 48.4% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 1537.6 | 32.6% |
| blst backend: final verify | none | 1.00 | 703.6 | 14.9% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 9.4 | 0.2% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 4710.8 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n6: native stages per VMS call (mode=native, calls=525, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 6.00 | 271.0 | 3.9% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 6.00 | 3717.9 | 53.6% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 2222.2 | 32.1% |
| blst backend: final verify | none | 1.00 | 706.4 | 10.2% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 13.3 | 0.2% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 6930.9 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n8: native stages per VMS call (mode=native, calls=525, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 8.00 | 362.4 | 4.4% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 8.00 | 4568.2 | 55.3% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 2621.9 | 31.7% |
| blst backend: final verify | none | 1.00 | 703.5 | 8.5% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 9.6 | 0.1% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 8265.7 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n16: native stages per VMS call (mode=native, calls=280, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 16.00 | 746.9 | 4.8% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 16.00 | 9424.2 | 61.1% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 4526.8 | 29.4% |
| blst backend: final verify | none | 1.00 | 702.2 | 4.6% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 12.2 | 0.1% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 15412.5 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n128: native stages per VMS call (mode=native, calls=42, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 128.00 | 6021.4 | 5.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 128.00 | 110136.4 | 92.2% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 2627.5 | 2.2% |
| blst backend: final verify | none | 1.00 | 702.3 | 0.6% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 12.6 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 119500.3 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:opt-native-default-n1: native stages per VMS call (mode=native, calls=1750, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 1.00 | 37.6 | 4.9% |
| subgroup check (G2 signatures) | acc | 1.00 | 29.4 | 3.8% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 1.00 | 111.9 | 14.5% |
| hash point normalization (batch to affine) | acc | 1.00 | 4.4 | 0.6% |
| scalar mult G2 signatures (+ lane sum) | acc | 1.00 | 44.6 | 5.8% |
| scalar mult G1 keys | acc | 1.00 | 25.3 | 3.3% |
| G1 normalization (batch to affine) | acc | 1.00 | 3.6 | 0.5% |
| Miller loops (range terms) | acc | 1.00 | 137.4 | 17.8% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 134.5 | 17.4% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 237.5 | 30.8% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 1.00 | 0.0 | 0.0% |
| context merge (blst_pairing_merge) | none | 0.00 | 0.0 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 1.00 | 0.4 | 0.0% |
| final-verify glue | derived | 1.00 | 4.3 | 0.6% |
| commit total (outer) | derived | 1.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 1.00 | 394.6 | 51.2% |
| native total (entry points + top-level calls outside them) | - | - | 771.0 | 100% |

items per range call: 1.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 0.2 |
| range phase (first range start -> last range end; parallel workers) | 394.6 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 1.1 |
| final verify | 376.3 |
| native window total | 772.3 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 4.2 |
| benchmark wall ns/op (this instrumented run) | 776.5 |

## S:opt-native-default-n8: native stages per VMS call (mode=native, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 4.00 | 299.9 | 6.7% |
| subgroup check (G2 signatures) | acc | 4.00 | 303.0 | 6.7% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 4.00 | 1069.1 | 23.7% |
| hash point normalization (batch to affine) | acc | 4.00 | 37.6 | 0.8% |
| scalar mult G2 signatures (+ lane sum) | acc | 4.00 | 481.0 | 10.7% |
| scalar mult G1 keys | acc | 4.00 | 282.7 | 6.3% |
| G1 normalization (batch to affine) | acc | 4.00 | 26.5 | 0.6% |
| Miller loops (range terms) | acc | 4.00 | 1598.9 | 35.5% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.3 | 3.0% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.4 | 5.3% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 19.7 | 0.4% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 3.3 | 0.1% |
| final-verify glue | derived | 1.00 | 5.4 | 0.1% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 4102.1 | 91.1% |
| native total (entry points + top-level calls outside them) | - | - | 4503.2 | 100% |

items per range call: 2.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.2 |
| range phase (first range start -> last range end; parallel workers) | 1084.9 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 25.7 |
| final verify | 381.1 |
| native window total | 1496.9 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 10.9 |
| benchmark wall ns/op (this instrumented run) | 1507.8 |

## S:opt-native-default-n32: native stages per VMS call (mode=native, calls=350, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 4.00 | 513.5 | 4.2% |
| subgroup check (G2 signatures) | acc | 4.00 | 895.9 | 7.3% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 4.00 | 3240.3 | 26.5% |
| hash point normalization (batch to affine) | acc | 4.00 | 72.1 | 0.6% |
| scalar mult G2 signatures (+ lane sum) | acc | 4.00 | 1449.3 | 11.8% |
| scalar mult G1 keys | acc | 4.00 | 527.2 | 4.3% |
| G1 normalization (batch to affine) | acc | 4.00 | 40.0 | 0.3% |
| Miller loops (range terms) | acc | 4.00 | 5094.7 | 41.6% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.3 | 1.1% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.7 | 2.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 19.4 | 0.2% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 3.0 | 0.0% |
| final-verify glue | derived | 1.00 | 5.5 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 11836.0 | 96.7% |
| native total (entry points + top-level calls outside them) | - | - | 12237.1 | 100% |

items per range call: 8.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.5 |
| range phase (first range start -> last range end; parallel workers) | 3032.4 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 26.2 |
| final verify | 381.5 |
| native window total | 3445.5 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 30.8 |
| benchmark wall ns/op (this instrumented run) | 3476.3 |

## S:opt-native-default-n1000: native stages per VMS call (mode=native, calls=21, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 125.00 | 17550.9 | 5.4% |
| subgroup check (G2 signatures) | acc | 125.00 | 27214.2 | 8.3% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 125.00 | 100112.3 | 30.6% |
| hash point normalization (batch to affine) | acc | 16.00 | 1548.3 | 0.5% |
| scalar mult G2 signatures (+ lane sum) | acc | 125.00 | 44632.2 | 13.6% |
| scalar mult G1 keys | acc | 125.00 | 17463.5 | 5.3% |
| G1 normalization (batch to affine) | acc | 16.00 | 624.9 | 0.2% |
| Miller loops (range terms) | acc | 16.00 | 117178.5 | 35.8% |
| GT accumulation into context | acc | 12.00 | 48.6 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 141.2 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 245.5 | 0.1% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.3 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 18.8 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 552.9 | 0.2% |
| final-verify glue | derived | 1.00 | 5.6 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.2 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 326926.3 | 99.9% |
| native total (entry points + top-level calls outside them) | - | - | 327338.3 | 100% |

items per range call: 250.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 8.2 |
| range phase (first range start -> last range end; parallel workers) | 84639.0 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 34.2 |
| final verify | 392.5 |
| native window total | 85073.9 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 801.9 |
| benchmark wall ns/op (this instrumented run) | 85875.8 |

## S:opt-width1-default-n8: native stages per VMS call (mode=width1, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 8.00 | 472.0 | 7.7% |
| subgroup check (G2 signatures) | acc | 8.00 | 460.0 | 7.5% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 8.00 | 1673.5 | 27.2% |
| hash point normalization (batch to affine) | acc | 8.00 | 60.8 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 8.00 | 694.2 | 11.3% |
| scalar mult G1 keys | acc | 8.00 | 423.9 | 6.9% |
| G1 normalization (batch to affine) | acc | 8.00 | 47.8 | 0.8% |
| Miller loops (range terms) | acc | 8.00 | 1888.0 | 30.7% |
| GT accumulation into context | acc | 4.00 | 13.5 | 0.2% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.5 | 2.2% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.6 | 3.9% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 18.1 | 0.3% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 21.7 | 0.4% |
| final-verify glue | derived | 1.00 | 5.2 | 0.1% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 5755.5 | 93.5% |
| native total (entry points + top-level calls outside them) | - | - | 6155.3 | 100% |

items per range call: 2.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.6 |
| range phase (first range start -> last range end; parallel workers) | 1512.5 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 25.8 |
| final verify | 381.4 |
| native window total | 1925.3 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 12.0 |
| benchmark wall ns/op (this instrumented run) | 1937.3 |

## S:opt-width1-default-n32: native stages per VMS call (mode=width1, calls=350, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 32.00 | 1934.6 | 8.2% |
| subgroup check (G2 signatures) | acc | 32.00 | 1884.9 | 8.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 32.00 | 6730.3 | 28.5% |
| hash point normalization (batch to affine) | acc | 32.00 | 241.2 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 32.00 | 2778.1 | 11.8% |
| scalar mult G1 keys | acc | 32.00 | 1685.1 | 7.1% |
| G1 normalization (batch to affine) | acc | 32.00 | 196.1 | 0.8% |
| Miller loops (range terms) | acc | 32.00 | 7538.7 | 31.9% |
| GT accumulation into context | acc | 28.00 | 98.4 | 0.4% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 137.2 | 0.6% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 240.4 | 1.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 18.5 | 0.1% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 129.9 | 0.5% |
| final-verify glue | derived | 1.00 | 5.3 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 23217.3 | 98.3% |
| native total (entry points + top-level calls outside them) | - | - | 23618.9 | 100% |

items per range call: 8.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.4 |
| range phase (first range start -> last range end; parallel workers) | 5951.8 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 26.4 |
| final verify | 382.9 |
| native window total | 6366.5 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 57.6 |
| benchmark wall ns/op (this instrumented run) | 6424.1 |

## S:opt-width1-default-n1000: native stages per VMS call (mode=width1, calls=14, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 1000.00 | 59133.5 | 7.8% |
| subgroup check (G2 signatures) | acc | 1000.00 | 59194.4 | 7.8% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 1000.00 | 239912.2 | 31.8% |
| hash point normalization (batch to affine) | acc | 1000.00 | 7553.0 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 1000.00 | 91267.6 | 12.1% |
| scalar mult G1 keys | acc | 1000.00 | 51967.2 | 6.9% |
| G1 normalization (batch to affine) | acc | 1000.00 | 5783.4 | 0.8% |
| Miller loops (range terms) | acc | 1000.00 | 230867.7 | 30.6% |
| GT accumulation into context | acc | 996.00 | 3548.0 | 0.5% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 139.2 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 242.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.4 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 16.2 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 4679.5 | 0.6% |
| final-verify glue | derived | 1.00 | 4.8 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.2 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 753906.5 | 99.9% |
| native total (entry points + top-level calls outside them) | - | - | 754309.2 | 100% |

items per range call: 250.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 9.7 |
| range phase (first range start -> last range end; parallel workers) | 195783.3 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 33.2 |
| final verify | 386.0 |
| native window total | 196212.2 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 854.7 |
| benchmark wall ns/op (this instrumented run) | 197066.9 |

## S:opt-native-Z32-n8: native stages per VMS call (mode=native, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 8.00 | 480.1 | 7.8% |
| subgroup check (G2 signatures) | acc | 8.00 | 463.0 | 7.5% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 8.00 | 1675.2 | 27.1% |
| hash point normalization (batch to affine) | acc | 8.00 | 60.3 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 8.00 | 704.0 | 11.4% |
| scalar mult G1 keys | acc | 8.00 | 420.3 | 6.8% |
| G1 normalization (batch to affine) | acc | 8.00 | 47.6 | 0.8% |
| Miller loops (range terms) | acc | 8.00 | 1907.1 | 30.8% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 137.4 | 2.2% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.9 | 3.9% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 9.00 | 0.2 | 0.0% |
| context merge (blst_pairing_merge) | none | 8.00 | 37.9 | 0.6% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 8.00 | 5.3 | 0.1% |
| final-verify glue | derived | 1.00 | 5.1 | 0.1% |
| commit total (outer) | derived | 10.00 | 0.2 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 8.00 | 5762.8 | 93.2% |
| native total (entry points + top-level calls outside them) | - | - | 6183.6 | 100% |

items per range call: 1.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 7.0 |
| range phase (first range start -> last range end; parallel workers) | 1506.4 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 42.5 |
| final verify | 382.5 |
| native window total | 1938.4 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 11.4 |
| benchmark wall ns/op (this instrumented run) | 1949.8 |

## S:opt-native-Z32-n32: native stages per VMS call (mode=native, calls=350, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 32.00 | 1938.1 | 8.2% |
| subgroup check (G2 signatures) | acc | 32.00 | 1866.0 | 7.9% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 32.00 | 6697.6 | 28.4% |
| hash point normalization (batch to affine) | acc | 32.00 | 241.1 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 32.00 | 2808.0 | 11.9% |
| scalar mult G1 keys | acc | 32.00 | 1694.0 | 7.2% |
| G1 normalization (batch to affine) | acc | 32.00 | 190.3 | 0.8% |
| Miller loops (range terms) | acc | 32.00 | 7574.0 | 32.1% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.4 | 0.6% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 240.1 | 1.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 33.00 | 0.4 | 0.0% |
| context merge (blst_pairing_merge) | none | 32.00 | 202.1 | 0.9% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 32.00 | 19.2 | 0.1% |
| final-verify glue | derived | 1.00 | 5.4 | 0.0% |
| commit total (outer) | derived | 34.00 | 0.7 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 32.00 | 23028.4 | 97.5% |
| native total (entry points + top-level calls outside them) | - | - | 23613.6 | 100% |

items per range call: 1.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 14.0 |
| range phase (first range start -> last range end; parallel workers) | 5873.7 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 137.5 |
| final verify | 382.0 |
| native window total | 6407.2 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 29.5 |
| benchmark wall ns/op (this instrumented run) | 6436.7 |

## S:opt-blst-default-n8: native stages per VMS call (mode=blst, calls=350, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 8.00 | 437.9 | 4.2% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 8.00 | 5759.5 | 55.5% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 706.2 | 6.8% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 6.00 | 3451.7 | 33.3% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 17.2 | 0.2% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 1.0 | 0.0% |
| final-verify glue | derived | 1.00 | 0.1 | 0.0% |
| commit total (outer) | derived | 6.00 | 3452.0 | 33.3% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 6198.4 | 59.7% |
| native total (entry points + top-level calls outside them) | - | - | 10374.0 | 100% |

items per range call: 2.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 4.6 |
| range phase (first range start -> last range end; parallel workers) | 1633.3 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 889.3 |
| final verify | 706.3 |
| native window total | 3233.5 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 10.7 |
| benchmark wall ns/op (this instrumented run) | 3244.2 |

## S:opt-blst-default-n32: native stages per VMS call (mode=blst, calls=175, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 32.00 | 1774.4 | 4.8% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 32.00 | 34768.4 | 93.3% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 708.7 | 1.9% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 6.00 | 0.1 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 19.8 | 0.1% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 3.4 | 0.0% |
| final-verify glue | derived | 1.00 | 0.1 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.4 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 36546.2 | 98.0% |
| native total (entry points + top-level calls outside them) | - | - | 37275.2 | 100% |

items per range call: 8.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 4.7 |
| range phase (first range start -> last range end; parallel workers) | 9425.9 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 27.9 |
| final verify | 708.7 |
| native window total | 10167.3 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 29.9 |
| benchmark wall ns/op (this instrumented run) | 10197.1 |

## S:blst-native-default-n1: native stages per VMS call (mode=native, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 1.00 | 36.2 | 2.5% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 1.00 | 416.1 | 28.6% |
| blst backend: commit (Miller of buffered pairs) | none | 1.00 | 298.4 | 20.5% |
| blst backend: final verify | none | 1.00 | 703.0 | 48.4% |
| context init (blst_pairing_init; malloc not included) | none | 1.00 | 0.0 | 0.0% |
| context merge (blst_pairing_merge) | none | 0.00 | 0.0 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 1453.8 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n32: native stages per VMS call (mode=native, calls=175, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 32.00 | 1499.2 | 5.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 32.00 | 27431.0 | 92.2% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 112.6 | 0.4% |
| blst backend: final verify | none | 1.00 | 703.0 | 2.4% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 9.9 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 29755.8 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n1000: native stages per VMS call (mode=native, calls=11, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 1000.00 | 47254.3 | 5.1% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 1000.00 | 873610.2 | 94.5% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 3099.9 | 0.3% |
| blst backend: final verify | none | 1.00 | 702.2 | 0.1% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 11.9 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 924678.5 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:opt-native-default-n3: native stages per VMS call (mode=native, calls=1400, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 3.00 | 144.4 | 6.6% |
| subgroup check (G2 signatures) | acc | 3.00 | 137.8 | 6.3% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 3.00 | 535.9 | 24.5% |
| hash point normalization (batch to affine) | acc | 3.00 | 20.9 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 3.00 | 214.2 | 9.8% |
| scalar mult G1 keys | acc | 3.00 | 142.1 | 6.5% |
| G1 normalization (batch to affine) | acc | 3.00 | 15.7 | 0.7% |
| Miller loops (range terms) | acc | 3.00 | 581.7 | 26.6% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 135.4 | 6.2% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 241.1 | 11.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 4.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 3.00 | 10.3 | 0.5% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 3.00 | 2.2 | 0.1% |
| final-verify glue | derived | 1.00 | 4.7 | 0.2% |
| commit total (outer) | derived | 5.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 3.00 | 1795.0 | 82.1% |
| native total (entry points + top-level calls outside them) | - | - | 2186.7 | 100% |

items per range call: 1.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 4.7 |
| range phase (first range start -> last range end; parallel workers) | 740.0 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 18.7 |
| final verify | 381.3 |
| native window total | 1144.7 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 6.6 |
| benchmark wall ns/op (this instrumented run) | 1151.3 |

## S:opt-native-default-n4: native stages per VMS call (mode=native, calls=1400, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 4.00 | 230.9 | 7.1% |
| subgroup check (G2 signatures) | acc | 4.00 | 228.6 | 7.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 4.00 | 840.6 | 25.8% |
| hash point normalization (batch to affine) | acc | 4.00 | 30.8 | 0.9% |
| scalar mult G2 signatures (+ lane sum) | acc | 4.00 | 351.4 | 10.8% |
| scalar mult G1 keys | acc | 4.00 | 211.7 | 6.5% |
| G1 normalization (batch to affine) | acc | 4.00 | 23.8 | 0.7% |
| Miller loops (range terms) | acc | 4.00 | 943.1 | 28.9% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.7 | 4.2% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.3 | 7.3% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 17.9 | 0.5% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 2.9 | 0.1% |
| final-verify glue | derived | 1.00 | 5.2 | 0.2% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 2863.8 | 87.8% |
| native total (entry points + top-level calls outside them) | - | - | 3263.1 | 100% |

items per range call: 1.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.3 |
| range phase (first range start -> last range end; parallel workers) | 774.9 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 24.7 |
| final verify | 381.2 |
| native window total | 1186.1 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 8.2 |
| benchmark wall ns/op (this instrumented run) | 1194.3 |

## S:opt-native-default-n6: native stages per VMS call (mode=native, calls=1050, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 3.00 | 212.7 | 7.0% |
| subgroup check (G2 signatures) | acc | 3.00 | 194.3 | 6.4% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 3.00 | 722.8 | 23.6% |
| hash point normalization (batch to affine) | acc | 3.00 | 25.6 | 0.8% |
| scalar mult G2 signatures (+ lane sum) | acc | 3.00 | 300.7 | 9.8% |
| scalar mult G1 keys | acc | 3.00 | 198.8 | 6.5% |
| G1 normalization (batch to affine) | acc | 3.00 | 17.6 | 0.6% |
| Miller loops (range terms) | acc | 3.00 | 994.7 | 32.5% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 134.8 | 4.4% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 238.7 | 7.8% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 4.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 3.00 | 10.2 | 0.3% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 3.00 | 2.6 | 0.1% |
| final-verify glue | derived | 1.00 | 4.7 | 0.2% |
| commit total (outer) | derived | 5.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 3.00 | 2669.7 | 87.3% |
| native total (entry points + top-level calls outside them) | - | - | 3058.4 | 100% |

items per range call: 2.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 4.9 |
| range phase (first range start -> last range end; parallel workers) | 1096.0 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 17.6 |
| final verify | 378.3 |
| native window total | 1496.8 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 7.7 |
| benchmark wall ns/op (this instrumented run) | 1504.6 |

## S:opt-native-default-n16: native stages per VMS call (mode=native, calls=700, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 4.00 | 323.1 | 4.5% |
| subgroup check (G2 signatures) | acc | 4.00 | 483.8 | 6.7% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 4.00 | 1850.2 | 25.6% |
| hash point normalization (batch to affine) | acc | 4.00 | 49.1 | 0.7% |
| scalar mult G2 signatures (+ lane sum) | acc | 4.00 | 809.5 | 11.2% |
| scalar mult G1 keys | acc | 4.00 | 407.5 | 5.6% |
| G1 normalization (batch to affine) | acc | 4.00 | 31.4 | 0.4% |
| Miller loops (range terms) | acc | 4.00 | 2877.5 | 39.8% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.1 | 1.9% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.6 | 3.3% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 19.3 | 0.3% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 3.3 | 0.0% |
| final-verify glue | derived | 1.00 | 5.4 | 0.1% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 6835.3 | 94.5% |
| native total (entry points + top-level calls outside them) | - | - | 7236.1 | 100% |

items per range call: 4.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.2 |
| range phase (first range start -> last range end; parallel workers) | 1790.5 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 26.2 |
| final verify | 381.2 |
| native window total | 2203.0 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 17.9 |
| benchmark wall ns/op (this instrumented run) | 2221.0 |

## S:opt-native-default-n128: native stages per VMS call (mode=native, calls=140, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 16.00 | 2176.2 | 5.0% |
| subgroup check (G2 signatures) | acc | 16.00 | 3534.4 | 8.2% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 16.00 | 12914.6 | 29.8% |
| hash point normalization (batch to affine) | acc | 4.00 | 209.3 | 0.5% |
| scalar mult G2 signatures (+ lane sum) | acc | 16.00 | 5764.8 | 13.3% |
| scalar mult G1 keys | acc | 16.00 | 2153.7 | 5.0% |
| G1 normalization (batch to affine) | acc | 4.00 | 90.8 | 0.2% |
| Miller loops (range terms) | acc | 4.00 | 16040.5 | 37.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 137.9 | 0.3% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 241.2 | 0.6% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 20.3 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 57.1 | 0.1% |
| final-verify glue | derived | 1.00 | 5.6 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.2 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 42941.3 | 99.1% |
| native total (entry points + top-level calls outside them) | - | - | 43346.6 | 100% |

items per range call: 32.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.6 |
| range phase (first range start -> last range end; parallel workers) | 11085.8 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 29.2 |
| final verify | 384.8 |
| native window total | 11505.3 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 109.3 |
| benchmark wall ns/op (this instrumented run) | 11614.6 |

## S:opt-width1-default-n16: native stages per VMS call (mode=width1, calls=525, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 16.00 | 962.3 | 8.0% |
| subgroup check (G2 signatures) | acc | 16.00 | 927.2 | 7.7% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 16.00 | 3346.3 | 28.0% |
| hash point normalization (batch to affine) | acc | 16.00 | 120.8 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 16.00 | 1386.5 | 11.6% |
| scalar mult G1 keys | acc | 16.00 | 847.6 | 7.1% |
| G1 normalization (batch to affine) | acc | 16.00 | 95.6 | 0.8% |
| Miller loops (range terms) | acc | 16.00 | 3778.6 | 31.6% |
| GT accumulation into context | acc | 12.00 | 42.2 | 0.4% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 136.4 | 1.1% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 239.3 | 2.0% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 18.2 | 0.2% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 57.6 | 0.5% |
| final-verify glue | derived | 1.00 | 5.2 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.1 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 11564.6 | 96.7% |
| native total (entry points + top-level calls outside them) | - | - | 11964.1 | 100% |

items per range call: 4.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.4 |
| range phase (first range start -> last range end; parallel workers) | 2965.1 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 25.6 |
| final verify | 380.9 |
| native window total | 3377.1 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 26.7 |
| benchmark wall ns/op (this instrumented run) | 3403.8 |

## S:opt-width1-default-n128: native stages per VMS call (mode=width1, calls=70, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 128.00 | 7769.8 | 8.2% |
| subgroup check (G2 signatures) | acc | 128.00 | 7732.0 | 8.1% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 128.00 | 28676.9 | 30.2% |
| hash point normalization (batch to affine) | acc | 128.00 | 960.4 | 1.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 128.00 | 11297.6 | 11.9% |
| scalar mult G1 keys | acc | 128.00 | 6701.9 | 7.1% |
| G1 normalization (batch to affine) | acc | 128.00 | 743.5 | 0.8% |
| Miller loops (range terms) | acc | 128.00 | 29612.2 | 31.2% |
| GT accumulation into context | acc | 124.00 | 434.0 | 0.5% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 1.00 | 139.7 | 0.1% |
| final verify: GT combine + final exponentiation | fin | 1.00 | 243.1 | 0.3% |
| final verify: aggregate signature to affine | fin | 1.00 | 0.1 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 0.00 | 0.0 | 0.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 0.00 | 0.0 | 0.0% |
| blst backend: commit (Miller of buffered pairs) | none | 0.00 | 0.0 | 0.0% |
| blst backend: final verify | none | 0.00 | 0.0 | 0.0% |
| context init (blst_pairing_init; malloc not included) | none | 5.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 4.00 | 16.9 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 4.00 | 571.5 | 0.6% |
| final-verify glue | derived | 1.00 | 4.9 | 0.0% |
| commit total (outer) | derived | 6.00 | 0.2 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 4.00 | 94499.9 | 99.6% |
| native total (entry points + top-level calls outside them) | - | - | 94905.0 | 100% |

items per range call: 32.00; nested stage calls (inside other stages) are excluded.

| wall phase of one VMS call | us |
|---|---:|
| first ctx init -> first range starts (main ctx, plan, goroutine launch, worker ctx init) | 5.4 |
| range phase (first range start -> last range end; parallel workers) | 24757.9 |
| last range end -> final verify (commits, merge tree, main merge, frees, channel sync) | 32.7 |
| final verify | 387.8 |
| native window total | 25183.8 |
| outside native window (Go buffers, scalars, entry/exit, last free) = ns/op - window | 91.1 |
| benchmark wall ns/op (this instrumented run) | 25274.8 |

## S:blst-native-default-n3: native stages per VMS call (mode=native, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 3.00 | 123.7 | 3.1% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 3.00 | 1850.5 | 46.0% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 1332.7 | 33.1% |
| blst backend: final verify | none | 1.00 | 703.2 | 17.5% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 13.3 | 0.3% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 4023.5 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n4: native stages per VMS call (mode=native, calls=875, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 4.00 | 178.2 | 3.8% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 4.00 | 2281.9 | 48.4% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 1537.6 | 32.6% |
| blst backend: final verify | none | 1.00 | 703.6 | 14.9% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 9.4 | 0.2% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 4710.8 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n6: native stages per VMS call (mode=native, calls=525, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 6.00 | 271.0 | 3.9% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 6.00 | 3717.9 | 53.6% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 2222.2 | 32.1% |
| blst backend: final verify | none | 1.00 | 706.4 | 10.2% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 13.3 | 0.2% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 6930.9 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n8: native stages per VMS call (mode=native, calls=525, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 8.00 | 362.4 | 4.4% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 8.00 | 4568.2 | 55.3% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 2621.9 | 31.7% |
| blst backend: final verify | none | 1.00 | 703.5 | 8.5% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 9.6 | 0.1% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 8265.7 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n16: native stages per VMS call (mode=native, calls=280, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 16.00 | 746.9 | 4.8% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 16.00 | 9424.2 | 61.1% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 4526.8 | 29.4% |
| blst backend: final verify | none | 1.00 | 702.2 | 4.6% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 12.2 | 0.1% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 15412.5 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

## S:blst-native-default-n128: native stages per VMS call (mode=native, calls=42, TSC 1190.4 MHz)

| stage | caller | calls/VMS | CPU us/VMS | share of native CPU |
|---|---|---:|---:|---:|
| decompression (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G2 signatures) | acc | 0.00 | 0.0 | 0.0% |
| subgroup check (G1 keys; expected 0: pk_grpchk=0) | acc | 0.00 | 0.0 | 0.0% |
| hash-to-curve (G2) | acc | 0.00 | 0.0 | 0.0% |
| hash point normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G2 signatures (+ lane sum) | acc | 0.00 | 0.0 | 0.0% |
| scalar mult G1 keys | acc | 0.00 | 0.0 | 0.0% |
| G1 normalization (batch to affine) | acc | 0.00 | 0.0 | 0.0% |
| Miller loops (range terms) | acc | 0.00 | 0.0 | 0.0% |
| GT accumulation into context | acc | 0.00 | 0.0 | 0.0% |
| BLST per-item aggregate (blst mode only) | acc | 0.00 | 0.0 | 0.0% |
| final verify: signature-term Miller | fin | 0.00 | 0.0 | 0.0% |
| final verify: GT combine + final exponentiation | fin | 0.00 | 0.0 | 0.0% |
| final verify: aggregate signature to affine | fin | 0.00 | 0.0 | 0.0% |
| commit (BLST, blst mode) | commit | 0.00 | 0.0 | 0.0% |
| blst backend: decompression | none | 128.00 | 6021.4 | 5.0% |
| blst backend: per-item aggregate (subgroup+hash+scalar mult, buffered Miller) | none | 128.00 | 110136.4 | 92.2% |
| blst backend: commit (Miller of buffered pairs) | none | 3.00 | 2627.5 | 2.2% |
| blst backend: final verify | none | 1.00 | 702.3 | 0.6% |
| context init (blst_pairing_init; malloc not included) | none | 3.00 | 0.1 | 0.0% |
| context merge (blst_pairing_merge) | none | 2.00 | 12.6 | 0.0% |
| range glue (padding, copies, Jacobian adds, loop) | derived | 0.00 | 0.0 | 0.0% |
| final-verify glue | derived | 0.00 | 0.0 | 0.0% |
| commit total (outer) | derived | 0.00 | 0.0 | 0.0% |
| range kernel total (avxpos4_vms8_accumulate) | outer | 0.00 | 0.0 | 0.0% |
| native total (entry points + top-level calls outside them) | - | - | 119500.3 | 100% |

items per range call: 0.00; nested stage calls (inside other stages) are excluded.

