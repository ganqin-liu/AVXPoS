# Fixed-input replay summary

Runs: blst-a (backend=blst, GOMAXPROCS=4, trace=True), opt-a (backend=opt, GOMAXPROCS=4, trace=True), opt-b (backend=opt, GOMAXPROCS=4, trace=True), blst-b (backend=blst, GOMAXPROCS=4, trace=True)

- blst-a: reps=5 blocks=640 accepted=640 rejected=0 post_state_match_all=True tampered=proposer:5/5 rejected, attestation:5/5 rejected
- opt-a: reps=5 blocks=640 accepted=640 rejected=0 post_state_match_all=True tampered=proposer:5/5 rejected, attestation:5/5 rejected
- opt-b: reps=5 blocks=640 accepted=640 rejected=0 post_state_match_all=True tampered=proposer:5/5 rejected, attestation:5/5 rejected
- blst-b: reps=5 blocks=640 accepted=640 rejected=0 post_state_match_all=True tampered=proposer:5/5 rejected, attestation:5/5 rejected

Cross-run identity: pairs compared=1920 mismatches=0 distinct final (head root, head state root, slot) across all runs/reps=1


## All blocks (all repetitions)

| run | n | total p50/p95/p99 (ms) | gossip_proposer_signature p50/p95/p99 (ms) | receive_block p50/p95/p99 (ms) | state_transition p50/p95/p99 (ms) | bls p50/p95/p99 (ms) | forkchoice_insert p50/p95/p99 (ms) | forkchoice_attestations p50/p95/p99 (ms) | forkchoice_head p50/p95/p99 (ms) | post_block_process p50/p95/p99 (ms) | send_fcu_and_save_head p50/p95/p99 (ms) | save_head p50/p95/p99 (ms) | prune_atts_from_pool p50/p95/p99 (ms) | save_post_state p50/p95/p99 (ms) | update_checkpoints p50/p95/p99 (ms) | get_prestate p50/p95/p99 (ms) | prune_op_pools p50/p95/p99 (ms) | execution_new_payload p50/p95/p99 (ms) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blst-a | 640 | 109.9/271.3/1063.0 | 1.1/2.2/2.4 | 108.8/270.3/1061.2 | 59.8/210.4/495.0 | 5.7/10.7/22.8 | 0.1/0.1/69.1 | 4.2/7.9/19.2 | 33.6/48.6/50.6 | 40.4/60.3/134.5 | 1.9/3.3/5.8 | 1.1/1.6/4.5 | 0.7/1.8/2.3 | 6.0/12.1/16.0 | 0.0/0.0/530.1 | 0.2/0.5/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-a | 640 | 96.8/230.6/997.6 | 0.7/1.0/1.8 | 96.0/229.7/996.5 | 47.4/169.9/543.8 | 3.0/5.2/13.0 | 0.1/0.1/57.0 | 4.2/8.0/19.2 | 33.7/48.8/50.7 | 40.4/61.2/128.5 | 1.8/3.3/5.5 | 1.1/1.6/4.3 | 0.7/1.9/2.2 | 5.7/11.7/17.5 | 0.0/0.0/581.8 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-b | 640 | 96.5/247.5/1002.0 | 0.7/0.9/1.8 | 95.8/246.6/1000.9 | 47.0/173.4/368.9 | 3.0/5.2/12.8 | 0.1/0.1/71.3 | 4.2/7.9/16.4 | 33.8/48.9/50.5 | 40.5/60.7/151.5 | 1.8/3.2/5.6 | 1.1/1.6/4.2 | 0.7/1.9/2.3 | 5.7/11.5/16.9 | 0.0/0.0/508.7 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| blst-b | 640 | 108.6/270.0/1000.4 | 1.1/2.2/2.4 | 107.5/268.8/998.2 | 58.9/206.8/358.2 | 5.7/10.6/22.8 | 0.1/0.1/69.4 | 4.2/8.0/16.5 | 33.6/48.7/51.0 | 40.4/62.2/136.1 | 1.8/3.4/5.8 | 1.1/1.6/4.5 | 0.7/2.0/2.3 | 6.2/12.4/18.3 | 0.0/0.0/534.2 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |

- total: p50 ratio blst-a/opt-a = 1.136, p95 ratio = 1.177, mean ratio = 1.112
- state_transition: p50 ratio blst-a/opt-a = 1.261, p95 ratio = 1.238, mean ratio = 1.203
- bls: p50 ratio blst-a/opt-a = 1.940, p95 ratio = 2.072, mean ratio = 1.816
- blst-a: BLS share of ReceiveBlock time = 3.9% (state transition share = 54.1%), BLS API calls/block = 3.5, api mix = {'single_verify': 970, 'fast_aggregate_verify': 640, 'verify_multiple_signatures': 640}
- opt-a: BLS share of ReceiveBlock time = 2.4% (state transition share = 50.0%), BLS API calls/block = 3.5, api mix = {'single_verify': 970, 'fast_aggregate_verify': 640, 'verify_multiple_signatures': 640}
- opt-b: BLS share of ReceiveBlock time = 2.4% (state transition share = 49.7%), BLS API calls/block = 3.5, api mix = {'single_verify': 970, 'fast_aggregate_verify': 640, 'verify_multiple_signatures': 640}
- blst-b: BLS share of ReceiveBlock time = 3.9% (state transition share = 53.6%), BLS API calls/block = 3.5, api mix = {'single_verify': 970, 'fast_aggregate_verify': 640, 'verify_multiple_signatures': 640}

## Repetitions >= 2 (warm process caches)

| run | n | total p50/p95/p99 (ms) | gossip_proposer_signature p50/p95/p99 (ms) | receive_block p50/p95/p99 (ms) | state_transition p50/p95/p99 (ms) | bls p50/p95/p99 (ms) | forkchoice_insert p50/p95/p99 (ms) | forkchoice_attestations p50/p95/p99 (ms) | forkchoice_head p50/p95/p99 (ms) | post_block_process p50/p95/p99 (ms) | send_fcu_and_save_head p50/p95/p99 (ms) | save_head p50/p95/p99 (ms) | prune_atts_from_pool p50/p95/p99 (ms) | save_post_state p50/p95/p99 (ms) | update_checkpoints p50/p95/p99 (ms) | get_prestate p50/p95/p99 (ms) | prune_op_pools p50/p95/p99 (ms) | execution_new_payload p50/p95/p99 (ms) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blst-a | 512 | 110.2/272.3/1105.6 | 1.1/2.2/2.4 | 109.1/271.2/1104.3 | 59.8/214.6/543.1 | 5.7/10.7/22.8 | 0.1/0.1/71.2 | 4.2/7.9/19.5 | 33.7/48.5/50.7 | 40.4/60.4/138.2 | 1.9/3.2/5.7 | 1.1/1.6/4.3 | 0.7/1.7/2.2 | 6.0/11.9/15.9 | 0.0/0.0/533.1 | 0.2/0.5/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-a | 512 | 96.9/238.1/1019.7 | 0.7/0.9/1.8 | 96.1/237.3/1017.9 | 47.3/172.8/618.5 | 3.0/5.2/13.1 | 0.1/0.1/57.7 | 4.2/8.0/19.2 | 33.7/48.8/50.7 | 40.4/61.1/127.3 | 1.8/3.3/5.5 | 1.1/1.6/4.3 | 0.7/1.9/2.2 | 5.7/11.7/17.1 | 0.0/0.0/588.2 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-b | 512 | 96.5/247.0/996.1 | 0.7/0.9/1.8 | 95.8/246.1/994.3 | 47.0/170.2/344.8 | 3.0/5.2/12.8 | 0.1/0.1/70.1 | 4.2/7.9/18.0 | 33.7/48.3/50.4 | 40.4/60.3/149.1 | 1.8/3.2/5.6 | 1.1/1.5/4.2 | 0.6/1.9/2.2 | 5.7/11.4/16.9 | 0.0/0.0/503.4 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| blst-b | 512 | 108.8/270.4/1004.0 | 1.1/2.2/2.4 | 107.7/269.2/1001.8 | 58.9/207.6/353.7 | 5.7/10.7/23.0 | 0.1/0.1/71.3 | 4.2/7.9/18.3 | 33.6/48.8/50.3 | 40.4/62.9/138.4 | 1.8/3.4/5.8 | 1.1/1.6/4.6 | 0.7/2.0/2.3 | 6.2/12.6/17.9 | 0.0/0.0/534.7 | 0.2/0.4/0.6 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |

- total: p50 ratio blst-a/opt-a = 1.138, p95 ratio = 1.144, mean ratio = 1.113
- state_transition: p50 ratio blst-a/opt-a = 1.263, p95 ratio = 1.242, mean ratio = 1.206
- bls: p50 ratio blst-a/opt-a = 1.933, p95 ratio = 2.068, mean ratio = 1.821
- blst-a: BLS share of ReceiveBlock time = 3.9% (state transition share = 54.2%), BLS API calls/block = 3.5, api mix = {'single_verify': 776, 'fast_aggregate_verify': 512, 'verify_multiple_signatures': 512}
- opt-a: BLS share of ReceiveBlock time = 2.4% (state transition share = 50.0%), BLS API calls/block = 3.5, api mix = {'single_verify': 776, 'fast_aggregate_verify': 512, 'verify_multiple_signatures': 512}
- opt-b: BLS share of ReceiveBlock time = 2.4% (state transition share = 49.7%), BLS API calls/block = 3.5, api mix = {'single_verify': 776, 'fast_aggregate_verify': 512, 'verify_multiple_signatures': 512}
- blst-b: BLS share of ReceiveBlock time = 3.9% (state transition share = 53.5%), BLS API calls/block = 3.5, api mix = {'single_verify': 776, 'fast_aggregate_verify': 512, 'verify_multiple_signatures': 512}

## Epoch-boundary blocks only

| run | n | total p50/p95/p99 (ms) | gossip_proposer_signature p50/p95/p99 (ms) | receive_block p50/p95/p99 (ms) | state_transition p50/p95/p99 (ms) | bls p50/p95/p99 (ms) | forkchoice_insert p50/p95/p99 (ms) | forkchoice_attestations p50/p95/p99 (ms) | forkchoice_head p50/p95/p99 (ms) | post_block_process p50/p95/p99 (ms) | send_fcu_and_save_head p50/p95/p99 (ms) | save_head p50/p95/p99 (ms) | prune_atts_from_pool p50/p95/p99 (ms) | save_post_state p50/p95/p99 (ms) | update_checkpoints p50/p95/p99 (ms) | get_prestate p50/p95/p99 (ms) | prune_op_pools p50/p95/p99 (ms) | execution_new_payload p50/p95/p99 (ms) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blst-a | 20 | 908.6/1464.7/1482.6 | 2.3/2.6/2.7 | 906.0/1462.4/1480.3 | 348.8/566.4/632.7 | 5.2/7.7/7.9 | 0.1/0.1/0.1 | 4.1/6.4/6.5 | 33.6/48.6/51.0 | 39.7/57.6/59.9 | 1.7/2.3/2.3 | 1.1/1.4/1.4 | 0.6/0.9/1.0 | 10.0/12.1/13.8 | 502.4/687.3/733.9 | 0.5/0.6/0.7 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-a | 20 | 931.7/1448.5/1473.1 | 1.8/2.0/2.1 | 929.9/1446.9/1471.5 | 331.8/653.7/705.5 | 2.9/3.8/4.6 | 0.1/0.1/0.1 | 4.1/7.2/8.1 | 33.6/49.4/50.0 | 39.6/58.8/59.1 | 1.7/2.0/2.5 | 1.0/1.3/1.3 | 0.6/0.9/1.3 | 9.9/18.4/26.3 | 514.2/626.7/644.9 | 0.5/0.6/0.7 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-b | 20 | 892.4/1098.6/1390.6 | 1.8/1.9/1.9 | 890.5/1096.8/1388.9 | 331.7/396.4/581.8 | 2.8/4.0/4.5 | 0.1/0.1/0.1 | 4.1/4.8/6.1 | 33.7/35.1/46.2 | 39.7/41.9/54.6 | 1.6/2.2/2.3 | 1.1/1.3/1.3 | 0.6/0.9/1.0 | 9.9/26.0/26.3 | 498.0/682.0/685.4 | 0.5/0.6/0.7 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| blst-b | 20 | 918.9/1057.9/1365.0 | 2.3/2.5/2.5 | 916.9/1055.6/1362.9 | 345.3/361.4/371.8 | 5.2/6.7/9.4 | 0.1/0.1/0.1 | 4.1/4.7/5.9 | 33.6/34.6/43.4 | 39.5/41.2/51.5 | 1.7/2.1/2.1 | 1.0/1.3/1.3 | 0.6/0.9/0.9 | 9.4/27.3/28.0 | 501.8/638.8/872.7 | 0.5/0.6/0.7 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |

- total: p50 ratio blst-a/opt-a = 0.975, p95 ratio = 1.011, mean ratio = 1.001
- state_transition: p50 ratio blst-a/opt-a = 1.051, p95 ratio = 0.866, mean ratio = 1.016
- bls: p50 ratio blst-a/opt-a = 1.786, p95 ratio = 2.049, mean ratio = 1.805
- blst-a: BLS share of ReceiveBlock time = 0.6% (state transition share = 38.3%), BLS API calls/block = 3.0, api mix = {'single_verify': 20, 'fast_aggregate_verify': 20, 'verify_multiple_signatures': 20}
- opt-a: BLS share of ReceiveBlock time = 0.3% (state transition share = 37.8%), BLS API calls/block = 3.0, api mix = {'single_verify': 20, 'fast_aggregate_verify': 20, 'verify_multiple_signatures': 20}
- opt-b: BLS share of ReceiveBlock time = 0.3% (state transition share = 37.0%), BLS API calls/block = 3.0, api mix = {'single_verify': 20, 'fast_aggregate_verify': 20, 'verify_multiple_signatures': 20}
- blst-b: BLS share of ReceiveBlock time = 0.6% (state transition share = 36.2%), BLS API calls/block = 3.0, api mix = {'single_verify': 20, 'fast_aggregate_verify': 20, 'verify_multiple_signatures': 20}

## Non-boundary blocks only

| run | n | total p50/p95/p99 (ms) | gossip_proposer_signature p50/p95/p99 (ms) | receive_block p50/p95/p99 (ms) | state_transition p50/p95/p99 (ms) | bls p50/p95/p99 (ms) | forkchoice_insert p50/p95/p99 (ms) | forkchoice_attestations p50/p95/p99 (ms) | forkchoice_head p50/p95/p99 (ms) | post_block_process p50/p95/p99 (ms) | send_fcu_and_save_head p50/p95/p99 (ms) | save_head p50/p95/p99 (ms) | prune_atts_from_pool p50/p95/p99 (ms) | save_post_state p50/p95/p99 (ms) | update_checkpoints p50/p95/p99 (ms) | get_prestate p50/p95/p99 (ms) | prune_op_pools p50/p95/p99 (ms) | execution_new_payload p50/p95/p99 (ms) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| blst-a | 620 | 109.5/202.7/309.3 | 1.1/2.2/2.3 | 108.4/200.7/307.5 | 59.5/145.9/228.4 | 5.8/10.7/22.8 | 0.1/0.1/70.6 | 4.2/7.9/19.4 | 33.6/48.6/50.5 | 40.4/60.3/137.1 | 1.9/3.3/5.8 | 1.1/1.6/4.5 | 0.7/1.9/2.3 | 6.0/12.1/16.0 | 0.0/0.0/0.0 | 0.2/0.4/0.5 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-a | 620 | 96.0/175.6/257.0 | 0.7/0.9/1.0 | 95.3/174.9/256.1 | 47.2/121.9/202.6 | 3.0/5.2/13.1 | 0.1/0.1/57.5 | 4.2/8.0/19.2 | 33.7/48.7/50.8 | 40.4/61.3/128.7 | 1.9/3.3/5.5 | 1.1/1.6/4.3 | 0.7/1.9/2.3 | 5.6/11.4/16.9 | 0.0/0.0/0.0 | 0.2/0.4/0.5 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| opt-b | 620 | 95.9/185.5/272.5 | 0.7/0.9/1.0 | 95.1/184.7/271.8 | 46.8/123.4/220.7 | 3.0/5.3/12.8 | 0.1/0.1/71.6 | 4.2/7.9/17.6 | 33.8/48.9/50.6 | 40.5/60.8/151.9 | 1.8/3.2/5.6 | 1.1/1.6/4.2 | 0.7/1.9/2.3 | 5.6/11.2/15.0 | 0.0/0.0/0.0 | 0.2/0.4/0.5 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |
| blst-b | 620 | 108.2/197.5/311.4 | 1.1/2.2/2.3 | 106.9/196.3/310.0 | 58.7/143.7/257.8 | 5.8/10.6/22.8 | 0.1/0.1/70.8 | 4.2/8.0/17.8 | 33.6/48.8/51.0 | 40.4/62.9/137.8 | 1.8/3.4/5.8 | 1.1/1.7/4.5 | 0.7/2.0/2.3 | 6.1/12.2/17.3 | 0.0/0.0/0.0 | 0.2/0.4/0.5 | 0.0/0.0/0.0 | 0.0/0.0/0.0 |

- total: p50 ratio blst-a/opt-a = 1.140, p95 ratio = 1.154, mean ratio = 1.142
- state_transition: p50 ratio blst-a/opt-a = 1.261, p95 ratio = 1.197, mean ratio = 1.239
- bls: p50 ratio blst-a/opt-a = 1.941, p95 ratio = 2.077, mean ratio = 1.816
- blst-a: BLS share of ReceiveBlock time = 4.7% (state transition share = 57.8%), BLS API calls/block = 3.5, api mix = {'single_verify': 950, 'fast_aggregate_verify': 620, 'verify_multiple_signatures': 620}
- opt-a: BLS share of ReceiveBlock time = 2.9% (state transition share = 53.3%), BLS API calls/block = 3.5, api mix = {'single_verify': 950, 'fast_aggregate_verify': 620, 'verify_multiple_signatures': 620}
- opt-b: BLS share of ReceiveBlock time = 2.9% (state transition share = 53.0%), BLS API calls/block = 3.5, api mix = {'single_verify': 950, 'fast_aggregate_verify': 620, 'verify_multiple_signatures': 620}
- blst-b: BLS share of ReceiveBlock time = 4.7% (state transition share = 57.7%), BLS API calls/block = 3.5, api mix = {'single_verify': 950, 'fast_aggregate_verify': 620, 'verify_multiple_signatures': 620}

## Tampered blocks (submitted before the genuine block at the tamper index, every repetition)

proposer = corrupted proposer signature (same root; must fail the gossip-time check); attestation = corrupted first attestation signature, proposer check skipped (malicious proposer model; must fail inside ReceiveBlock).

- blst-a / proposer: submitted 5, rejected 5 at ['gossip_proposer_signature']; wall time p50 1.3 ms (state transition p50 - ms, BLS p50 1.2 ms, BLS api mix {'single_verify': 5}); error: ['invalid signature']
- blst-a / attestation: submitted 5, rejected 5 at ['receive_block']; wall time p50 234.6 ms (state transition p50 234.3 ms, BLS p50 30.5 ms, BLS api mix {'single_verify': 125, 'fast_aggregate_verify': 5, 'verify_multiple_signatures': 5}); error: ["validator execution and consensus: failed to validate consensus state transition function: could not batch verify signature: some signatures are invalid. details:\nsignature 'attestation signature' is "]
- opt-a / proposer: submitted 5, rejected 5 at ['gossip_proposer_signature']; wall time p50 0.9 ms (state transition p50 - ms, BLS p50 0.8 ms, BLS api mix {'single_verify': 5}); error: ['invalid signature']
- opt-a / attestation: submitted 5, rejected 5 at ['receive_block']; wall time p50 208.3 ms (state transition p50 208.0 ms, BLS p50 18.0 ms, BLS api mix {'single_verify': 125, 'fast_aggregate_verify': 5, 'verify_multiple_signatures': 5}); error: ["validator execution and consensus: failed to validate consensus state transition function: could not batch verify signature: some signatures are invalid. details:\nsignature 'attestation signature' is "]
- opt-b / proposer: submitted 5, rejected 5 at ['gossip_proposer_signature']; wall time p50 0.9 ms (state transition p50 - ms, BLS p50 0.7 ms, BLS api mix {'single_verify': 5}); error: ['invalid signature']
- opt-b / attestation: submitted 5, rejected 5 at ['receive_block']; wall time p50 208.7 ms (state transition p50 208.4 ms, BLS p50 17.9 ms, BLS api mix {'single_verify': 125, 'fast_aggregate_verify': 5, 'verify_multiple_signatures': 5}); error: ["validator execution and consensus: failed to validate consensus state transition function: could not batch verify signature: some signatures are invalid. details:\nsignature 'attestation signature' is "]
- blst-b / proposer: submitted 5, rejected 5 at ['gossip_proposer_signature']; wall time p50 1.4 ms (state transition p50 - ms, BLS p50 1.2 ms, BLS api mix {'single_verify': 5}); error: ['invalid signature']
- blst-b / attestation: submitted 5, rejected 5 at ['receive_block']; wall time p50 230.7 ms (state transition p50 230.3 ms, BLS p50 31.0 ms, BLS api mix {'single_verify': 125, 'fast_aggregate_verify': 5, 'verify_multiple_signatures': 5}); error: ["validator execution and consensus: failed to validate consensus state transition function: could not batch verify signature: some signatures are invalid. details:\nsignature 'attestation signature' is "]

## Per-repetition block import p50/p95 (ms) and warm-up

- blst-a: rep1: 109.2/240.7, rep2: 112.5/270.5, rep3: 108.7/270.8, rep4: 109.6/255.6, rep5: 110.5/277.7; warm-up (ReceiveBlockBatch) per rep: 32 blocks in 41.8 s, 32 blocks in 9.6 s, 32 blocks in 9.4 s, 32 blocks in 9.6 s, 32 blocks in 9.4 s
  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 2.5 ms, p95 10.8 ms, max 2047.4 ms
- opt-a: rep1: 96.0/210.2, rep2: 97.6/239.2, rep3: 94.1/202.8, rep4: 98.8/215.5, rep5: 98.0/240.5; warm-up (ReceiveBlockBatch) per rep: 32 blocks in 17.1 s, 32 blocks in 9.1 s, 32 blocks in 9.2 s, 32 blocks in 9.0 s, 32 blocks in 8.7 s
  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 2.5 ms, p95 12.4 ms, max 2113.4 ms
- opt-b: rep1: 97.3/248.2, rep2: 94.4/248.9, rep3: 96.6/236.4, rep4: 97.3/237.2, rep5: 98.5/244.2; warm-up (ReceiveBlockBatch) per rep: 32 blocks in 17.2 s, 32 blocks in 8.2 s, 32 blocks in 8.6 s, 32 blocks in 9.0 s, 32 blocks in 8.9 s
  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 2.5 ms, p95 11.7 ms, max 2108.4 ms
- blst-b: rep1: 108.3/246.7, rep2: 109.2/260.4, rep3: 110.0/231.0, rep4: 109.3/284.0, rep5: 107.7/247.6; warm-up (ReceiveBlockBatch) per rep: 32 blocks in 41.1 s, 32 blocks in 9.5 s, 32 blocks in 9.6 s, 32 blocks in 9.3 s, 32 blocks in 9.8 s
  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 2.5 ms, p95 12.8 ms, max 2086.0 ms
