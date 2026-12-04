#!/usr/bin/env python3
"""Aggregate fixed-input replay results.

usage: analyze_replay.py --out DIR --run blst=/path/blst.jsonl[:/path/blst-trace.jsonl] --run opt=...

Per run (backend): per-block percentiles (ms) of ReceiveBlock wall time and of
the stage timers (state transition, fork-choice insert/attestations/head,
post-state save, checkpoint update, mocked execution/DA), BLS verification
time per block attributed from the tracer (sum of bls_api durations whose
start lies inside the block's ReceiveBlock window) and the tampered-block
outcome. Across runs: identity of acceptance, post-state roots, head roots and
final head state root per (rep, index). Writes summary.json and summary.md.
"""
import argparse
import bisect
import json
import statistics
from collections import Counter, defaultdict
from pathlib import Path

STAGES = ['gossip_proposer_signature', 'receive_block', 'state_transition', 'validate_execution_and_consensus', 'get_prestate', 'save_post_state',
          'post_block_process', 'forkchoice_insert', 'forkchoice_attestations', 'forkchoice_head',
          'send_fcu_and_save_head', 'fcu_get_args', 'save_head', 'set_head', 'save_head_root_db', 'prune_atts_from_pool',
          'prune_op_pools', 'report_post_block', 'update_checkpoints', 'data_availability', 'execution_new_payload']


def pct(values, q):
    if not values:
        return None
    vs = sorted(values)
    k = (len(vs) - 1) * q
    lo, hi = int(k), min(int(k) + 1, len(vs) - 1)
    return vs[lo] + (vs[hi] - vs[lo]) * (k - lo)


def stats_ms(values_ns):
    v = [x / 1e6 for x in values_ns if x is not None]
    if not v:
        return {'n': 0}
    return {'n': len(v), 'mean': statistics.fmean(v), 'p50': pct(v, 0.5), 'p95': pct(v, 0.95), 'p99': pct(v, 0.99),
            'max': max(v), 'min': min(v)}


def load_jsonl(path):
    out = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if line:
                out.append(json.loads(line))
    return out


def load_trace(path):
    starts, durs, apis = [], [], []
    events = load_jsonl(path)
    recs = []
    for e in events:
        if e.get('kind') != 'bls_api':
            continue
        end = e['time_unix_ns']
        d = e.get('duration_ns', 0)
        recs.append((end - d, d, e.get('api', ''), e.get('outcome', '')))
    recs.sort()
    for s, d, a, o in recs:
        starts.append(s)
        durs.append(d)
        apis.append((a, o))
    return starts, durs, apis


def attribute_bls(block, trace):
    if trace is None:
        return None, None, None
    starts, durs, apis = trace
    lo = bisect.bisect_left(starts, block['start_unix_ns'])
    hi = bisect.bisect_right(starts, block['end_unix_ns'])
    total = sum(durs[lo:hi])
    calls = Counter(a for a, _ in apis[lo:hi])
    invalid = sum(1 for _, o in apis[lo:hi] if o and o != 'valid')
    return total, dict(calls), invalid


def summarize_run(label, records, trace):
    blocks = [r for r in records if r.get('kind') == 'block' and not r.get('tampered')]
    tampered = [r for r in records if r.get('kind') == 'block' and r.get('tampered')]
    reps = [r for r in records if r.get('kind') == 'rep_summary']
    for b in blocks + tampered:
        b['bls_ns'], b['bls_calls'], b['bls_invalid'] = attribute_bls(b, trace)
        if 'receive_block_ns' in b:
            b['stages_ns']['receive_block'] = b['receive_block_ns']
    res = {'label': label, 'backend': blocks[0]['backend'] if blocks else None,
           'backend_requested': blocks[0].get('backend_requested') if blocks else None,
           'trace_enabled': blocks[0].get('trace_enabled') if blocks else None,
           'gomaxprocs': blocks[0].get('gomaxprocs') if blocks else None,
           'num_cpu': blocks[0].get('num_cpu') if blocks else None,
           'reps': len(reps), 'blocks_per_rep': len(blocks) // max(1, len(reps)),
           'blocks': len(blocks), 'accepted': sum(1 for b in blocks if b['accepted']),
           'rejected': sum(1 for b in blocks if not b['accepted']),
           'post_state_match_all': all(b.get('post_state_match') for b in blocks if b['accepted']),
           'tampered': {mode: {'n': len(ts), 'rejected': sum(1 for t in ts if not t['accepted']),
                               'rejected_at': sorted({t.get('rejected_at', '') for t in ts}),
                               'errors': sorted({t.get('error', '')[:200] for t in ts}),
                               'total_ms': stats_ms([t['total_ns'] for t in ts]),
                               'state_transition_ms': stats_ms([t['stages_ns'].get('state_transition') for t in ts]),
                               'bls_ms': stats_ms([t['bls_ns'] for t in ts if t.get('bls_ns') is not None]),
                               'bls_calls': dict(sum((Counter(t['bls_calls'] or {}) for t in ts), Counter()))}
                        for mode, ts in ((m, [t for t in tampered if t.get('tamper_mode', 'proposer') == m]) for m in ('proposer', 'attestation'))},
           'rep_summaries': reps}

    def group(name, sel):
        g = {'n': len(sel), 'total_ms': stats_ms([b['total_ns'] for b in sel]), 'idle_wait_ms': stats_ms([b.get('idle_wait_ns') for b in sel if b.get('idle_wait_ns') is not None])}
        for s in STAGES:
            g[s + '_ms'] = stats_ms([b['stages_ns'].get(s) for b in sel if s in b['stages_ns']])
        if trace is not None:
            g['bls_ms'] = stats_ms([b['bls_ns'] for b in sel])
            g['bls_calls_per_block'] = statistics.fmean([sum(b['bls_calls'].values()) for b in sel]) if sel else None
            g['bls_fraction_of_total'] = (sum(b['bls_ns'] for b in sel) / sum(b['total_ns'] for b in sel)) if sel else None
            g['bls_api_counts'] = dict(sum((Counter(b['bls_calls']) for b in sel), Counter()))
        g['state_transition_fraction_of_total'] = (sum(b['stages_ns'].get('state_transition', 0) for b in sel) / sum(b['total_ns'] for b in sel)) if sel else None
        res[name] = g

    group('all', blocks)
    group('warm_reps_ge2', [b for b in blocks if b['rep'] >= 2])
    group('rep1', [b for b in blocks if b['rep'] == 1])
    group('epoch_boundary', [b for b in blocks if b.get('epoch_boundary')])
    group('non_boundary', [b for b in blocks if not b.get('epoch_boundary')])
    group('finalized_moved', [b for b in blocks if b.get('finalized_moved')])
    res['per_rep_total_ms'] = {r: stats_ms([b['total_ns'] for b in blocks if b['rep'] == r]) for r in sorted({b['rep'] for b in blocks})}
    res['_blocks'] = blocks
    return res


def cross_check(runs):
    keyed = {}
    for r in runs:
        for b in r['_blocks']:
            keyed[(r['label'], b['rep'], b['index'])] = b
    labels = [r['label'] for r in runs]
    mism = []
    compared = 0
    if len(labels) >= 2:
        base = runs[0]
        for b in base['_blocks']:
            for other in runs[1:]:
                o = keyed.get((other['label'], b['rep'], b['index']))
                if o is None:
                    continue
                compared += 1
                if (b['accepted'], b.get('post_state_root'), b['head_root'], b['expected_state_root']) != \
                        (o['accepted'], o.get('post_state_root'), o['head_root'], o['expected_state_root']):
                    mism.append({'rep': b['rep'], 'index': b['index'], base['label']: [b['accepted'], b.get('post_state_root'), b['head_root']],
                                 other['label']: [o['accepted'], o.get('post_state_root'), o['head_root']]})
    heads = {(r['label'], s['rep']): (s['head_root'], s['head_state_root'], s['head_slot']) for r in runs for s in r['rep_summaries']}
    distinct_final = sorted({v for v in heads.values()})
    return {'pairs_compared': compared, 'mismatches': mism, 'final_heads': {f'{k[0]}/rep{k[1]}': v for k, v in heads.items()},
            'distinct_final_head_states': len(distinct_final)}


def fmt(s, key='p50'):
    if not s or s.get('n', 0) == 0 or s.get(key) is None:
        return '-'
    return f"{s[key]:.1f}"


def write_md(out, runs, cross, args):
    L = []
    L.append(f"# Fixed-input replay summary\n")
    L.append(f"Runs: {', '.join(r['label'] + ' (backend=' + str(r['backend']) + ', GOMAXPROCS=' + str(r['gomaxprocs']) + ', trace=' + str(r['trace_enabled']) + ')' for r in runs)}\n")
    for r in runs:
        L.append(f"- {r['label']}: reps={r['reps']} blocks={r['blocks']} accepted={r['accepted']} rejected={r['rejected']} "
                 f"post_state_match_all={r['post_state_match_all']} tampered=" + ', '.join(f"{m}:{v['rejected']}/{v['n']} rejected" for m, v in r['tampered'].items()))
    L.append(f"\nCross-run identity: pairs compared={cross['pairs_compared']} mismatches={len(cross['mismatches'])} "
             f"distinct final (head root, head state root, slot) across all runs/reps={cross['distinct_final_head_states']}\n")
    for grp, title in (('all', 'All blocks (all repetitions)'), ('warm_reps_ge2', 'Repetitions >= 2 (warm process caches)'),
                       ('epoch_boundary', 'Epoch-boundary blocks only'), ('non_boundary', 'Non-boundary blocks only')):
        L.append(f"\n## {title}\n")
        cols = ['total', 'gossip_proposer_signature', 'receive_block', 'state_transition', 'bls', 'forkchoice_insert', 'forkchoice_attestations', 'forkchoice_head',
                'post_block_process', 'send_fcu_and_save_head', 'save_head', 'prune_atts_from_pool', 'save_post_state', 'update_checkpoints', 'get_prestate', 'prune_op_pools', 'execution_new_payload']
        L.append('| run | n | ' + ' | '.join(f"{c} p50/p95/p99 (ms)" for c in cols) + ' |')
        L.append('|' + '---|' * (len(cols) + 2))
        for r in runs:
            g = r[grp]
            cells = []
            for c in cols:
                s = g.get(c + '_ms')
                cells.append(f"{fmt(s,'p50')}/{fmt(s,'p95')}/{fmt(s,'p99')}")
            L.append(f"| {r['label']} | {g['n']} | " + ' | '.join(cells) + ' |')
        if len(runs) >= 2:
            L.append('')
            for c in ('total', 'state_transition', 'bls'):
                a, b = runs[0][grp].get(c + '_ms', {}), runs[1][grp].get(c + '_ms', {})
                if a.get('n') and b.get('n') and a.get('p50') and b.get('p50'):
                    L.append(f"- {c}: p50 ratio {runs[0]['label']}/{runs[1]['label']} = {a['p50']/b['p50']:.3f}, "
                             f"p95 ratio = {a['p95']/b['p95']:.3f}, mean ratio = {a['mean']/b['mean']:.3f}")
        for r in runs:
            g = r[grp]
            if g.get('bls_fraction_of_total') is not None:
                L.append(f"- {r['label']}: BLS share of ReceiveBlock time = {100*g['bls_fraction_of_total']:.1f}% "
                         f"(state transition share = {100*g['state_transition_fraction_of_total']:.1f}%), "
                         f"BLS API calls/block = {g['bls_calls_per_block']:.1f}, api mix = {g['bls_api_counts']}")
    L.append("\n## Tampered blocks (submitted before the genuine block at the tamper index, every repetition)\n")
    L.append("proposer = corrupted proposer signature (same root; must fail the gossip-time check); "
             "attestation = corrupted first attestation signature, proposer check skipped (malicious proposer model; must fail inside ReceiveBlock).\n")
    for r in runs:
        for mode, t in r['tampered'].items():
            L.append(f"- {r['label']} / {mode}: submitted {t['n']}, rejected {t['rejected']} at {t['rejected_at']}; wall time p50 {fmt(t['total_ms'])} ms "
                     f"(state transition p50 {fmt(t['state_transition_ms'])} ms, BLS p50 {fmt(t['bls_ms'])} ms, BLS api mix {t['bls_calls']}); error: {t['errors']}")
    L.append("\n## Per-repetition block import p50/p95 (ms) and warm-up\n")
    for r in runs:
        L.append(f"- {r['label']}: " + ', '.join(f"rep{k}: {fmt(v)}/{fmt(v,'p95')}" for k, v in r['per_rep_total_ms'].items())
                 + '; warm-up (ReceiveBlockBatch) per rep: ' + ', '.join(f"{s_.get('warmup_blocks', 0)} blocks in {s_.get('warmup_ns', 0)/1e9:.1f} s" for s_ in r['rep_summaries']))
        L.append(f"  idle wait between blocks (not timed; next-slot cache / epoch caches) p50 {fmt(r['all'].get('idle_wait_ms'))} ms, p95 {fmt(r['all'].get('idle_wait_ms'),'p95')} ms, max {fmt(r['all'].get('idle_wait_ms'),'max')} ms")
    if cross['mismatches']:
        L.append("\n## MISMATCHES\n")
        for m in cross['mismatches'][:50]:
            L.append(f"- {m}")
    (out / 'summary.md').write_text('\n'.join(L) + '\n')
    write_identity(out, runs)


def write_identity(out, runs):
    """Per-(rep, index) identity table across runs: acceptance, post-state root, head root, head slot,
    justified/finalized epochs; one line per block, 'identical' column per row (identity.md + identity.json)."""
    keyed = {(r['label'], b['rep'], b['index']): b for r in runs for b in r['_blocks']}
    labels = [r['label'] for r in runs]
    keys = sorted({(b['rep'], b['index']) for r in runs for b in r['_blocks']})
    rows, L = [], []
    L.append('# Per-block identity across runs: ' + ', '.join(labels) + '\n')
    L.append('| rep | index | slot | expected state root (block.state_root) | ' + ' | '.join(f'{l} accepted/post-state==expected/head slot' for l in labels)
             + ' | post-state roots identical | head roots identical | justified/finalized identical | identical |')
    L.append('|' + '---|' * (6 + len(labels)))
    n_ident = 0
    for rep, idx in keys:
        bs = [keyed.get((l, rep, idx)) for l in labels]
        if any(b is None for b in bs):
            continue
        psr = {b.get('post_state_root') for b in bs}
        hr = {b['head_root'] for b in bs}
        jf = {(b.get('fc_justified_epoch'), b.get('fc_finalized_epoch')) for b in bs}
        acc = {b['accepted'] for b in bs}
        ident = len(psr) == 1 and len(hr) == 1 and len(jf) == 1 and len(acc) == 1 and all(b.get('post_state_match') for b in bs)
        n_ident += ident
        rows.append({'rep': rep, 'index': idx, 'slot': bs[0]['slot'], 'expected_state_root': bs[0]['expected_state_root'],
                     'post_state_roots': {l: b.get('post_state_root') for l, b in zip(labels, bs)},
                     'head_roots': {l: b['head_root'] for l, b in zip(labels, bs)}, 'identical': ident})
        L.append(f"| {rep} | {idx} | {bs[0]['slot']} | {bs[0]['expected_state_root'][:18]}... | "
                 + ' | '.join(f"{b['accepted']}/{b.get('post_state_match')}/{b['head_slot']}" for b in bs)
                 + f" | {len(psr) == 1} | {len(hr) == 1} | {len(jf) == 1} | {ident} |")
    L.insert(1, f'Rows (rep, index) present in all runs: {len(rows)}; identical in every column: {n_ident}; differing: {len(rows) - n_ident}\n')
    (out / 'identity.md').write_text('\n'.join(L) + '\n')
    (out / 'identity.json').write_text(json.dumps({'rows': rows, 'identical': n_ident, 'total': len(rows)}, indent=1) + '\n')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out', required=True, type=Path)
    ap.add_argument('--run', action='append', required=True, help='LABEL=records.jsonl[:trace.jsonl]')
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    runs = []
    for spec in args.run:
        label, rest = spec.split('=', 1)
        parts = rest.split(':')
        records = load_jsonl(parts[0])
        trace = load_trace(parts[1]) if len(parts) > 1 and Path(parts[1]).exists() else None
        runs.append(summarize_run(label, records, trace))
    cross = cross_check(runs)
    write_md(args.out, runs, cross, args)
    for r in runs:
        per_block = [{k: v for k, v in b.items() if k not in ('stage_calls',)} for b in r.pop('_blocks')]
        (args.out / f"{r['label']}-per-block.json").write_text(json.dumps(per_block, indent=1) + '\n')
    (args.out / 'summary.json').write_text(json.dumps({'runs': runs, 'cross': cross}, indent=2, default=str) + '\n')
    print((args.out / 'summary.md').read_text())


if __name__ == '__main__':
    main()
