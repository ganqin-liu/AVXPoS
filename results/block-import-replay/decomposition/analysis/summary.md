# Fixed-input replay summary

Runs: blst-a (backend=blst, GOMAXPROCS=4, trace=True), opt-a (backend=opt, GOMAXPROCS=4, trace=True), aux-a (backend=opt, GOMAXPROCS=4, trace=True), aux-b (backend=opt, GOMAXPROCS=4, trace=True), opt-b (backend=opt, GOMAXPROCS=4, trace=True), blst-b (backend=blst, GOMAXPROCS=4, trace=True)

- blst-a: reps=5 blocks=640 accepted=640 rejected=0 post_state_match_all=True tampered=proposer:5/5 rejected, attestation:5/5 rejected
- opt-a: reps=5 blocks=640 accepted=640 rejected=0 post_state_match_all=True tampered=proposer:5/5 rejected, attestation:5/5 rejected
- aux-a: reps=5 blocks=640 accepted=640 rejected=0 post_state_match_all=True tampered=proposer:5/5 rejected, attestation:5/5 rejected
- aux-b: reps=5 blocks=640 accepted=640 rejected=0 post_state_match_all=True tampered=proposer:5/5 rejected, attestation:5/5 rejected
- opt-b: reps=5 blocks=640 accepted=640 rejected=0 post_state_match_all=True tampered=proposer:5/5 rejected, attestation:5/5 rejected
- blst-b: reps=5 blocks=640 accepted=640 rejected=0 post_state_match_all=True tampered=proposer:5/5 rejected, attestation:5/5 rejected

Cross-run identity: pairs compared=3200 mismatches=0 distinct final (head root, head state root, slot) across all runs/reps=1


## All blocks (all repetitions)

| run | n | total p50/p95/p99 (ms) | gossip_proposer_signature p50/p95/p99 (ms) | receive_block p50/p95/p99 (ms) | state_transition p50/p95/p99 (ms) | bls p50/p95/p99 (ms) | forkchoice_insert p50/p95/p99 (ms) | forkchoice_attestations p50/p95/p99 (ms) | forkchoice_head p50/p95/p99 (ms) | post_block_process p50/p95/p99 (ms) | send_fcu_and_save_head p50/p95/p99 (ms) | save_head p50/p95/p99 (ms) | prune_atts_from_pool p50/p95/p99 (ms) | save_post_state p50/p95/p99 (ms) | update_checkpoints p50/p95/p99 (ms) | get_prestate p50/p95/p99 (ms) | prune_op_pools p50/p95/p99 (ms) | execution_new_payload p50/p95/p99 (ms) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blst-a | 640 | 110.0/269.7/1050.7 | 1.3/2.2/2.5 | 108.9/267.2/1048.3 | 58.8/204.7/376.6 | 5.9/10.6/24.1 | 0.1/0.1/64.9 | 4.2/8.0/17.6 | 35.2/46.7/51.3 | 41.9/61.6/139.8 | 1.8/3.3/5.6 | 1.1/1.5/4.2 | 0.7/1.9/2.3 | 6.0/12.1/18.0 | 0.0/0.0/504.1 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-a | 640 | 98.2/251.2/1024.1 | 0.7/1.0/1.8 | 97.5/250.5/1022.9 | 47.2/170.6/352.8 | 3.0/5.3/12.8 | 0.1/0.1/71.4 | 4.2/8.0/18.8 | 35.3/49.7/52.5 | 41.9/68.7/146.3 | 1.8/3.5/5.9 | 1.1/1.6/4.5 | 0.7/1.9/2.4 | 5.5/11.8/17.8 | 0.0/0.0/532.4 | 0.2/0.5/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| aux-a | 640 | 108.9/264.1/1002.2 | 0.8/1.0/1.9 | 108.1/263.3/1000.8 | 57.1/196.1/378.1 | 3.0/5.2/13.1 | 0.1/0.1/73.6 | 4.2/7.9/18.9 | 35.3/49.9/51.5 | 41.9/62.3/140.1 | 1.9/3.3/5.7 | 1.1/1.7/4.5 | 0.7/1.9/2.3 | 6.1/12.4/17.3 | 0.0/0.0/504.3 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| aux-b | 640 | 108.4/260.9/999.9 | 0.8/1.0/1.9 | 107.6/260.2/998.3 | 57.1/201.1/381.1 | 3.0/5.2/13.3 | 0.1/0.1/67.8 | 4.2/7.9/16.9 | 35.3/50.0/51.3 | 41.9/61.2/139.3 | 1.8/3.4/5.5 | 1.1/1.6/4.1 | 0.7/1.9/2.4 | 6.1/11.9/15.9 | 0.0/0.0/561.3 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-b | 640 | 100.3/246.4/1090.7 | 0.7/1.0/1.8 | 99.6/245.5/1089.2 | 48.4/169.0/431.7 | 3.0/5.3/13.3 | 0.1/0.1/67.3 | 4.2/7.9/15.4 | 35.5/50.3/51.8 | 42.2/62.1/140.6 | 1.9/3.4/5.7 | 1.1/1.6/4.3 | 0.7/1.9/2.4 | 5.8/11.3/15.9 | 0.0/0.0/527.4 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| blst-b | 640 | 111.9/279.4/1038.2 | 1.3/2.3/2.6 | 110.7/278.1/1035.8 | 59.3/206.9/412.4 | 5.8/10.9/24.4 | 0.1/0.1/75.3 | 4.2/8.0/18.4 | 35.4/50.1/52.3 | 42.0/67.6/146.4 | 1.8/3.4/6.8 | 1.1/1.7/4.8 | 0.7/2.0/2.5 | 6.1/12.5/18.8 | 0.0/0.0/516.3 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |

- total: p50 ratio blst-a/opt-a = 1.120, p95 ratio = 1.074, mean ratio = 1.085
- state_transition: p50 ratio blst-a/opt-a = 1.245, p95 ratio = 1.199, mean ratio = 1.178
- bls: p50 ratio blst-a/opt-a = 1.952, p95 ratio = 2.005, mean ratio = 1.820
- blst-a: BLS share of ReceiveBlock time = 4.0% (state transition share = 53.3%), BLS API calls/block = 3.5, api mix = {'single_verify': 970, 'fast_aggregate_verify': 640, 'verify_multiple_signatures': 640}
- opt-a: BLS share of ReceiveBlock time = 2.4% (state transition share = 49.1%), BLS API calls/block = 3.5, api mix = {'single_verify': 970, 'fast_aggregate_verify': 640, 'verify_multiple_signatures': 640}
- aux-a: BLS share of ReceiveBlock time = 2.2% (state transition share = 52.3%), BLS API calls/block = 3.5, api mix = {'single_verify': 970, 'fast_aggregate_verify': 640, 'verify_multiple_signatures': 640}
- aux-b: BLS share of ReceiveBlock time = 2.2% (state transition share = 53.2%), BLS API calls/block = 3.5, api mix = {'single_verify': 970, 'fast_aggregate_verify': 640, 'verify_multiple_signatures': 640}
- opt-b: BLS share of ReceiveBlock time = 2.4% (state transition share = 49.1%), BLS API calls/block = 3.5, api mix = {'single_verify': 970, 'fast_aggregate_verify': 640, 'verify_multiple_signatures': 640}
- blst-b: BLS share of ReceiveBlock time = 4.0% (state transition share = 53.3%), BLS API calls/block = 3.5, api mix = {'single_verify': 970, 'fast_aggregate_verify': 640, 'verify_multiple_signatures': 640}

## Repetitions >= 2 (warm process caches)

| run | n | total p50/p95/p99 (ms) | gossip_proposer_signature p50/p95/p99 (ms) | receive_block p50/p95/p99 (ms) | state_transition p50/p95/p99 (ms) | bls p50/p95/p99 (ms) | forkchoice_insert p50/p95/p99 (ms) | forkchoice_attestations p50/p95/p99 (ms) | forkchoice_head p50/p95/p99 (ms) | post_block_process p50/p95/p99 (ms) | send_fcu_and_save_head p50/p95/p99 (ms) | save_head p50/p95/p99 (ms) | prune_atts_from_pool p50/p95/p99 (ms) | save_post_state p50/p95/p99 (ms) | update_checkpoints p50/p95/p99 (ms) | get_prestate p50/p95/p99 (ms) | prune_op_pools p50/p95/p99 (ms) | execution_new_payload p50/p95/p99 (ms) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blst-a | 512 | 110.0/270.4/1070.9 | 1.3/2.2/2.5 | 108.8/268.4/1068.5 | 58.7/204.4/376.7 | 5.8/10.5/24.0 | 0.1/0.1/73.5 | 4.2/7.9/17.7 | 35.3/47.2/51.3 | 41.9/61.4/140.5 | 1.8/3.3/5.7 | 1.1/1.5/4.3 | 0.7/1.9/2.3 | 6.0/12.1/17.4 | 0.0/0.0/502.4 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-a | 512 | 98.0/251.7/1005.3 | 0.7/1.0/1.8 | 97.2/251.0/1003.5 | 47.1/170.6/348.0 | 3.0/5.3/12.8 | 0.1/0.1/72.4 | 4.2/7.9/19.0 | 35.3/48.9/52.6 | 41.8/70.8/148.8 | 1.8/3.3/5.9 | 1.1/1.6/4.5 | 0.7/1.9/2.3 | 5.6/11.7/24.7 | 0.0/0.0/521.2 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| aux-a | 512 | 108.9/264.9/1164.1 | 0.8/1.0/1.9 | 108.1/264.2/1163.1 | 57.0/197.4/372.7 | 3.0/5.3/13.2 | 0.1/0.1/77.8 | 4.2/7.9/19.0 | 35.3/49.9/51.5 | 41.8/62.5/141.6 | 1.8/3.3/5.7 | 1.1/1.7/4.5 | 0.7/1.9/2.3 | 6.1/12.4/18.6 | 0.0/0.0/497.3 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| aux-b | 512 | 108.6/266.9/1002.4 | 0.8/1.1/1.9 | 107.8/266.2/1000.8 | 57.2/204.6/381.8 | 3.0/5.2/13.3 | 0.1/0.1/73.7 | 4.2/7.9/18.2 | 35.3/50.0/51.2 | 41.9/62.0/140.8 | 1.8/3.4/5.6 | 1.1/1.6/4.3 | 0.7/1.9/2.5 | 6.1/11.9/15.9 | 0.0/0.0/570.1 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-b | 512 | 100.6/241.8/1167.8 | 0.7/1.0/1.8 | 99.8/240.9/1167.0 | 48.5/165.5/450.9 | 3.0/5.3/13.3 | 0.1/0.1/67.4 | 4.2/7.8/17.1 | 35.5/50.4/51.8 | 42.2/61.8/141.5 | 1.9/3.3/5.6 | 1.1/1.6/4.3 | 0.7/1.9/2.2 | 5.8/11.3/16.3 | 0.0/0.0/531.6 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| blst-b | 512 | 111.6/276.0/1046.1 | 1.3/2.3/2.5 | 110.4/274.9/1043.7 | 59.2/206.1/394.8 | 5.9/10.8/24.4 | 0.1/0.1/78.1 | 4.2/8.0/18.4 | 35.4/50.0/52.5 | 42.1/69.8/140.6 | 1.8/3.4/6.9 | 1.1/1.7/4.8 | 0.7/2.0/2.3 | 6.1/12.5/17.3 | 0.0/0.0/511.4 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |

- total: p50 ratio blst-a/opt-a = 1.123, p95 ratio = 1.075, mean ratio = 1.087
- state_transition: p50 ratio blst-a/opt-a = 1.247, p95 ratio = 1.199, mean ratio = 1.180
- bls: p50 ratio blst-a/opt-a = 1.938, p95 ratio = 1.999, mean ratio = 1.822
- blst-a: BLS share of ReceiveBlock time = 4.0% (state transition share = 53.1%), BLS API calls/block = 3.5, api mix = {'single_verify': 776, 'fast_aggregate_verify': 512, 'verify_multiple_signatures': 512}
- opt-a: BLS share of ReceiveBlock time = 2.4% (state transition share = 49.0%), BLS API calls/block = 3.5, api mix = {'single_verify': 776, 'fast_aggregate_verify': 512, 'verify_multiple_signatures': 512}
- aux-a: BLS share of ReceiveBlock time = 2.2% (state transition share = 52.2%), BLS API calls/block = 3.5, api mix = {'single_verify': 776, 'fast_aggregate_verify': 512, 'verify_multiple_signatures': 512}
- aux-b: BLS share of ReceiveBlock time = 2.2% (state transition share = 53.2%), BLS API calls/block = 3.5, api mix = {'single_verify': 776, 'fast_aggregate_verify': 512, 'verify_multiple_signatures': 512}
- opt-b: BLS share of ReceiveBlock time = 2.4% (state transition share = 48.9%), BLS API calls/block = 3.5, api mix = {'single_verify': 776, 'fast_aggregate_verify': 512, 'verify_multiple_signatures': 512}
- blst-b: BLS share of ReceiveBlock time = 4.0% (state transition share = 53.1%), BLS API calls/block = 3.5, api mix = {'single_verify': 776, 'fast_aggregate_verify': 512, 'verify_multiple_signatures': 512}

## Epoch-boundary blocks only

| run | n | total p50/p95/p99 (ms) | gossip_proposer_signature p50/p95/p99 (ms) | receive_block p50/p95/p99 (ms) | state_transition p50/p95/p99 (ms) | bls p50/p95/p99 (ms) | forkchoice_insert p50/p95/p99 (ms) | forkchoice_attestations p50/p95/p99 (ms) | forkchoice_head p50/p95/p99 (ms) | post_block_process p50/p95/p99 (ms) | send_fcu_and_save_head p50/p95/p99 (ms) | save_head p50/p95/p99 (ms) | prune_atts_from_pool p50/p95/p99 (ms) | save_post_state p50/p95/p99 (ms) | update_checkpoints p50/p95/p99 (ms) | get_prestate p50/p95/p99 (ms) | prune_op_pools p50/p95/p99 (ms) | execution_new_payload p50/p95/p99 (ms) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blst-a | 20 | 912.4/1099.4/1413.3 | 2.3/2.6/2.6 | 910.0/1097.0/1410.9 | 346.0/391.0/582.5 | 5.2/7.6/7.8 | 0.1/0.1/0.1 | 4.2/6.0/6.5 | 35.4/43.9/49.2 | 41.2/51.8/58.1 | 1.6/2.3/2.7 | 1.0/1.4/1.7 | 0.6/1.0/1.0 | 9.2/26.9/28.0 | 499.4/629.4/704.2 | 0.5/0.7/0.7 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-a | 20 | 905.7/1094.0/1515.1 | 1.8/2.0/2.0 | 904.1/1092.2/1513.3 | 335.4/370.9/607.0 | 2.8/3.7/4.5 | 0.1/0.1/0.1 | 4.1/4.7/6.1 | 35.5/40.1/49.2 | 41.5/46.7/57.6 | 1.7/2.3/2.3 | 1.1/1.2/1.3 | 0.6/1.0/1.3 | 10.6/29.1/30.6 | 510.6/653.0/765.1 | 0.5/0.6/0.7 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| aux-a | 20 | 904.9/1420.3/1425.4 | 1.8/2.1/2.2 | 903.1/1418.5/1423.6 | 343.3/381.9/416.4 | 2.8/3.7/4.4 | 0.1/0.1/0.1 | 4.1/6.3/6.6 | 35.4/49.1/49.6 | 41.2/58.4/58.4 | 1.7/2.3/2.5 | 1.1/1.2/1.5 | 0.6/1.0/1.0 | 10.2/16.0/24.0 | 496.2/847.7/913.9 | 0.5/0.6/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| aux-b | 20 | 933.3/1038.6/1415.5 | 1.8/2.0/2.1 | 931.3/1036.8/1413.8 | 345.1/396.7/660.7 | 3.0/3.7/3.7 | 0.1/0.1/0.1 | 4.2/5.0/6.2 | 35.3/38.9/48.6 | 41.1/45.7/56.9 | 1.6/2.0/2.0 | 1.0/1.2/1.2 | 0.6/0.8/0.8 | 8.9/12.6/29.2 | 510.2/617.5/627.7 | 0.5/0.6/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-b | 20 | 905.7/1388.8/1413.4 | 1.8/2.0/2.0 | 903.8/1387.1/1411.6 | 334.0/459.3/472.6 | 2.9/4.7/4.7 | 0.1/0.1/0.1 | 4.1/6.4/6.4 | 35.6/48.3/49.7 | 41.8/57.0/58.3 | 1.7/2.2/2.3 | 1.1/1.3/1.3 | 0.6/0.9/1.0 | 9.5/16.1/25.0 | 511.0/796.3/872.9 | 0.5/0.7/0.7 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| blst-b | 20 | 912.3/1148.9/1450.7 | 2.3/2.6/2.8 | 909.9/1146.6/1448.5 | 348.9/426.1/494.8 | 5.3/6.9/7.4 | 0.1/0.1/0.1 | 4.1/4.8/6.0 | 35.4/44.4/47.8 | 41.3/50.5/56.0 | 1.6/2.0/2.2 | 1.0/1.3/1.3 | 0.6/0.9/1.0 | 9.0/27.8/28.1 | 504.3/659.4/818.2 | 0.5/0.7/0.7 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |

- total: p50 ratio blst-a/opt-a = 1.007, p95 ratio = 1.005, mean ratio = 0.997
- state_transition: p50 ratio blst-a/opt-a = 1.032, p95 ratio = 1.054, mean ratio = 1.030
- bls: p50 ratio blst-a/opt-a = 1.853, p95 ratio = 2.027, mean ratio = 1.792
- blst-a: BLS share of ReceiveBlock time = 0.6% (state transition share = 37.9%), BLS API calls/block = 3.0, api mix = {'single_verify': 20, 'fast_aggregate_verify': 20, 'verify_multiple_signatures': 20}
- opt-a: BLS share of ReceiveBlock time = 0.3% (state transition share = 36.7%), BLS API calls/block = 3.0, api mix = {'single_verify': 20, 'fast_aggregate_verify': 20, 'verify_multiple_signatures': 20}
- aux-a: BLS share of ReceiveBlock time = 0.3% (state transition share = 36.1%), BLS API calls/block = 3.0, api mix = {'single_verify': 20, 'fast_aggregate_verify': 20, 'verify_multiple_signatures': 20}
- aux-b: BLS share of ReceiveBlock time = 0.3% (state transition share = 38.1%), BLS API calls/block = 3.0, api mix = {'single_verify': 20, 'fast_aggregate_verify': 20, 'verify_multiple_signatures': 20}
- opt-b: BLS share of ReceiveBlock time = 0.3% (state transition share = 36.1%), BLS API calls/block = 3.0, api mix = {'single_verify': 20, 'fast_aggregate_verify': 20, 'verify_multiple_signatures': 20}
- blst-b: BLS share of ReceiveBlock time = 0.6% (state transition share = 37.4%), BLS API calls/block = 3.0, api mix = {'single_verify': 20, 'fast_aggregate_verify': 20, 'verify_multiple_signatures': 20}

## Non-boundary blocks only

| run | n | total p50/p95/p99 (ms) | gossip_proposer_signature p50/p95/p99 (ms) | receive_block p50/p95/p99 (ms) | state_transition p50/p95/p99 (ms) | bls p50/p95/p99 (ms) | forkchoice_insert p50/p95/p99 (ms) | forkchoice_attestations p50/p95/p99 (ms) | forkchoice_head p50/p95/p99 (ms) | post_block_process p50/p95/p99 (ms) | send_fcu_and_save_head p50/p95/p99 (ms) | save_head p50/p95/p99 (ms) | prune_atts_from_pool p50/p95/p99 (ms) | save_post_state p50/p95/p99 (ms) | update_checkpoints p50/p95/p99 (ms) | get_prestate p50/p95/p99 (ms) | prune_op_pools p50/p95/p99 (ms) | execution_new_payload p50/p95/p99 (ms) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blst-a | 620 | 109.7/199.1/295.3 | 1.3/2.1/2.3 | 108.4/197.8/294.0 | 58.6/142.5/238.9 | 5.9/10.7/24.1 | 0.1/0.1/68.1 | 4.2/8.1/17.7 | 35.2/46.7/51.3 | 41.9/61.9/140.3 | 1.8/3.3/5.7 | 1.1/1.5/4.3 | 0.7/2.0/2.3 | 5.9/12.0/16.5 | 0.0/0.0/0.0 | 0.2/0.3/0.5 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-a | 620 | 97.7/193.5/281.8 | 0.7/0.9/1.1 | 96.9/192.6/280.9 | 47.1/128.0/204.8 | 3.0/5.3/12.8 | 0.1/0.1/72.2 | 4.2/8.0/18.9 | 35.3/49.7/52.6 | 42.0/69.8/148.0 | 1.8/3.5/5.9 | 1.1/1.6/4.5 | 0.7/1.9/2.5 | 5.5/11.5/15.3 | 0.0/0.0/0.0 | 0.2/0.4/0.5 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| aux-a | 620 | 108.1/194.9/274.0 | 0.8/1.0/1.0 | 107.3/194.1/273.0 | 56.9/134.1/214.0 | 3.0/5.2/13.2 | 0.1/0.1/76.6 | 4.2/7.9/19.0 | 35.3/50.0/51.5 | 41.9/62.8/141.1 | 1.9/3.3/5.7 | 1.1/1.7/4.5 | 0.7/1.9/2.3 | 6.0/12.2/17.0 | 0.0/0.0/0.0 | 0.2/0.4/0.5 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| aux-b | 620 | 107.8/195.7/368.7 | 0.8/1.0/1.1 | 107.1/194.7/367.8 | 57.0/135.4/295.8 | 3.0/5.3/13.3 | 0.1/0.1/72.0 | 4.2/7.9/17.9 | 35.3/50.0/51.3 | 42.0/61.6/140.3 | 1.8/3.4/5.5 | 1.1/1.6/4.1 | 0.7/1.9/2.5 | 6.0/11.9/15.6 | 0.0/0.0/0.0 | 0.2/0.4/0.5 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-b | 620 | 99.8/180.6/262.7 | 0.7/0.9/1.1 | 99.0/179.9/261.8 | 48.3/122.3/201.0 | 3.0/5.3/13.3 | 0.1/0.1/67.3 | 4.2/7.9/16.6 | 35.5/50.4/51.8 | 42.2/62.1/141.2 | 1.9/3.4/5.7 | 1.1/1.6/4.3 | 0.7/1.9/2.4 | 5.6/11.2/15.0 | 0.0/0.0/0.0 | 0.2/0.3/0.5 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| blst-b | 620 | 111.1/220.4/328.4 | 1.3/2.2/2.5 | 109.9/219.1/326.4 | 59.1/149.0/264.8 | 5.8/10.9/24.4 | 0.1/0.1/77.3 | 4.2/8.0/18.4 | 35.4/50.1/52.4 | 42.1/72.2/148.2 | 1.9/3.5/6.9 | 1.1/1.8/4.8 | 0.7/2.0/2.5 | 6.0/12.4/17.3 | 0.0/0.0/0.0 | 0.2/0.4/0.5 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |

- total: p50 ratio blst-a/opt-a = 1.123, p95 ratio = 1.029, mean ratio = 1.107
- state_transition: p50 ratio blst-a/opt-a = 1.245, p95 ratio = 1.113, mean ratio = 1.205
- bls: p50 ratio blst-a/opt-a = 1.953, p95 ratio = 2.034, mean ratio = 1.821
- blst-a: BLS share of ReceiveBlock time = 4.8% (state transition share = 56.8%), BLS API calls/block = 3.5, api mix = {'single_verify': 950, 'fast_aggregate_verify': 620, 'verify_multiple_signatures': 620}
- opt-a: BLS share of ReceiveBlock time = 2.9% (state transition share = 52.2%), BLS API calls/block = 3.5, api mix = {'single_verify': 950, 'fast_aggregate_verify': 620, 'verify_multiple_signatures': 620}
- aux-a: BLS share of ReceiveBlock time = 2.7% (state transition share = 56.2%), BLS API calls/block = 3.5, api mix = {'single_verify': 950, 'fast_aggregate_verify': 620, 'verify_multiple_signatures': 620}
- aux-b: BLS share of ReceiveBlock time = 2.7% (state transition share = 56.8%), BLS API calls/block = 3.5, api mix = {'single_verify': 950, 'fast_aggregate_verify': 620, 'verify_multiple_signatures': 620}
- opt-b: BLS share of ReceiveBlock time = 2.9% (state transition share = 52.5%), BLS API calls/block = 3.5, api mix = {'single_verify': 950, 'fast_aggregate_verify': 620, 'verify_multiple_signatures': 620}
- blst-b: BLS share of ReceiveBlock time = 4.8% (state transition share = 56.9%), BLS API calls/block = 3.5, api mix = {'single_verify': 950, 'fast_aggregate_verify': 620, 'verify_multiple_signatures': 620}

## Tampered blocks (submitted before the genuine block at the tamper index, every repetition)

proposer = corrupted proposer signature (same root; must fail the gossip-time check); attestation = corrupted first attestation signature, proposer check skipped (malicious proposer model; must fail inside ReceiveBlock).

- blst-a / proposer: submitted 5, rejected 5 at ['gossip_proposer_signature']; wall time p50 1.2 ms (state transition p50 - ms, BLS p50 1.1 ms, BLS api mix {'single_verify': 5}); error: ['invalid signature']
- blst-a / attestation: submitted 5, rejected 5 at ['receive_block']; wall time p50 232.2 ms (state transition p50 231.9 ms, BLS p50 31.6 ms, BLS api mix {'single_verify': 125, 'fast_aggregate_verify': 5, 'verify_multiple_signatures': 5}); error: ["validator execution and consensus: failed to validate consensus state transition function: could not batch verify signature: some signatures are invalid. details:\nsignature 'attestation signature' is "]
- opt-a / proposer: submitted 5, rejected 5 at ['gossip_proposer_signature']; wall time p50 0.8 ms (state transition p50 - ms, BLS p50 0.7 ms, BLS api mix {'single_verify': 5}); error: ['invalid signature']
- opt-a / attestation: submitted 5, rejected 5 at ['receive_block']; wall time p50 207.4 ms (state transition p50 207.1 ms, BLS p50 18.0 ms, BLS api mix {'single_verify': 125, 'fast_aggregate_verify': 5, 'verify_multiple_signatures': 5}); error: ["validator execution and consensus: failed to validate consensus state transition function: could not batch verify signature: some signatures are invalid. details:\nsignature 'attestation signature' is "]
- aux-a / proposer: submitted 5, rejected 5 at ['gossip_proposer_signature']; wall time p50 0.9 ms (state transition p50 - ms, BLS p50 0.8 ms, BLS api mix {'single_verify': 5}); error: ['invalid signature']
- aux-a / attestation: submitted 5, rejected 5 at ['receive_block']; wall time p50 219.3 ms (state transition p50 218.9 ms, BLS p50 17.7 ms, BLS api mix {'single_verify': 125, 'fast_aggregate_verify': 5, 'verify_multiple_signatures': 5}); error: ["validator execution and consensus: failed to validate consensus state transition function: could not batch verify signature: some signatures are invalid. details:\nsignature 'attestation signature' is "]
- aux-b / proposer: submitted 5, rejected 5 at ['gossip_proposer_signature']; wall time p50 0.9 ms (state transition p50 - ms, BLS p50 0.7 ms, BLS api mix {'single_verify': 5}); error: ['invalid signature']
- aux-b / attestation: submitted 5, rejected 5 at ['receive_block']; wall time p50 218.1 ms (state transition p50 217.7 ms, BLS p50 17.6 ms, BLS api mix {'single_verify': 125, 'fast_aggregate_verify': 5, 'verify_multiple_signatures': 5}); error: ["validator execution and consensus: failed to validate consensus state transition function: could not batch verify signature: some signatures are invalid. details:\nsignature 'attestation signature' is "]
- opt-b / proposer: submitted 5, rejected 5 at ['gossip_proposer_signature']; wall time p50 0.8 ms (state transition p50 - ms, BLS p50 0.7 ms, BLS api mix {'single_verify': 5}); error: ['invalid signature']
- opt-b / attestation: submitted 5, rejected 5 at ['receive_block']; wall time p50 208.1 ms (state transition p50 207.8 ms, BLS p50 18.1 ms, BLS api mix {'single_verify': 125, 'fast_aggregate_verify': 5, 'verify_multiple_signatures': 5}); error: ["validator execution and consensus: failed to validate consensus state transition function: could not batch verify signature: some signatures are invalid. details:\nsignature 'attestation signature' is "]
- blst-b / proposer: submitted 5, rejected 5 at ['gossip_proposer_signature']; wall time p50 1.3 ms (state transition p50 - ms, BLS p50 1.2 ms, BLS api mix {'single_verify': 5}); error: ['invalid signature']
- blst-b / attestation: submitted 5, rejected 5 at ['receive_block']; wall time p50 233.2 ms (state transition p50 232.9 ms, BLS p50 33.0 ms, BLS api mix {'single_verify': 125, 'fast_aggregate_verify': 5, 'verify_multiple_signatures': 5}); error: ["validator execution and consensus: failed to validate consensus state transition function: could not batch verify signature: some signatures are invalid. details:\nsignature 'attestation signature' is "]

## Per-repetition block import p50/p95 (ms) and warm-up

- blst-a: rep1: 110.7/244.7, rep2: 112.0/249.2, rep3: 109.8/263.6, rep4: 108.4/231.2, rep5: 110.2/283.5; warm-up (ReceiveBlockBatch) per rep: 32 blocks in 41.6 s, 32 blocks in 9.8 s, 32 blocks in 9.9 s, 32 blocks in 9.5 s, 32 blocks in 9.0 s
  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 2.5 ms, p95 14.9 ms, max 2072.0 ms
- opt-a: rep1: 99.4/237.4, rep2: 95.8/239.0, rep3: 99.4/244.8, rep4: 100.0/280.4, rep5: 98.9/235.8; warm-up (ReceiveBlockBatch) per rep: 32 blocks in 17.1 s, 32 blocks in 8.2 s, 32 blocks in 8.5 s, 32 blocks in 8.9 s, 32 blocks in 8.8 s
  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 2.5 ms, p95 14.6 ms, max 1996.9 ms
- aux-a: rep1: 109.0/236.7, rep2: 109.2/268.6, rep3: 109.4/231.1, rep4: 107.7/254.8, rep5: 109.0/242.9; warm-up (ReceiveBlockBatch) per rep: 32 blocks in 41.3 s, 32 blocks in 9.3 s, 32 blocks in 9.6 s, 32 blocks in 9.3 s, 32 blocks in 9.6 s
  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 2.5 ms, p95 14.4 ms, max 2174.7 ms
- aux-b: rep1: 107.5/254.1, rep2: 110.6/256.3, rep3: 109.0/254.9, rep4: 106.4/235.9, rep5: 110.5/356.0; warm-up (ReceiveBlockBatch) per rep: 32 blocks in 40.9 s, 32 blocks in 9.4 s, 32 blocks in 10.3 s, 32 blocks in 9.7 s, 32 blocks in 9.2 s
  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 2.5 ms, p95 14.8 ms, max 2185.2 ms
- opt-b: rep1: 99.2/240.3, rep2: 99.5/209.9, rep3: 107.8/241.8, rep4: 98.9/231.5, rep5: 99.6/239.8; warm-up (ReceiveBlockBatch) per rep: 32 blocks in 17.2 s, 32 blocks in 9.0 s, 32 blocks in 8.9 s, 32 blocks in 9.0 s, 32 blocks in 10.1 s
  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 2.5 ms, p95 11.8 ms, max 2308.5 ms
- blst-b: rep1: 112.6/287.6, rep2: 109.9/283.4, rep3: 115.0/279.6, rep4: 110.0/268.0, rep5: 112.3/264.0; warm-up (ReceiveBlockBatch) per rep: 32 blocks in 41.3 s, 32 blocks in 10.1 s, 32 blocks in 10.1 s, 32 blocks in 9.7 s, 32 blocks in 9.8 s
  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 2.5 ms, p95 13.8 ms, max 1988.7 ms
