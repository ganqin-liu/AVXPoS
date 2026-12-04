#!/usr/bin/env python3
"""Static branch / memory-index audit of the revision BLS12-381 archive.

Input : objdump -d -r -Mintel -w listings of libavxpos4_vms8.a (archive.asm) and libblst.a (libblst.asm).
Output: function_summary.tsv, branches/<fn>.branches, coefficient_closure*.txt, generated_kernels.tsv,
        vector_to_gpr_in_closure.txt.  Classification of each branch is done manually (results/timing/static-audit),
        this script only extracts evidence.
"""
import collections, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import asmparse as A

OUT = os.path.dirname(os.path.abspath(__file__))
F = A.parse(os.path.join(OUT, 'archive.asm'))
B = A.parse(os.path.join(OUT, 'libblst.asm'))
byname = collections.defaultdict(list)
for k, f in F.items():
    byname[f['name']].append(k)

# ---- audited verification-path functions (revision equivalents of the 26 functions of the original audit) ----
AUDIT = [
    # obj, function, class, notes
    ('vms8_route.o', 'avxpos4_vms8_accumulate', 'VMS main path (coefficients)', 'Prysm opt_accumulate: compressed-sig decode, subgroup checks, coefficient scalar mult, hash-to-G2, Miller (static helpers inlined)'),
    ('vms8_route.o', 'avxpos4_vms8_commit', 'VMS main path', 'pairing-context commit'),
    ('vms8_route.o', 'avxpos4_vms8_finalverify', 'VMS main path', 'final verification entry'),
    ('vms8_route.o', 'PAIRING_FinalVerify_vec', 'VMS main path', 'GT comparison with one'),
    ('vms8_route.o', 'avxpos4_ref_pairing_chk_n_mul_n_aggr_pk_in_g1_mloop_n_msg32_scalar64_vec', 'Affine MAV path (coefficients)', 'affine signature/pubkey/message weighted path'),
    ('vms8_route.o', 'avxpos4_vms8_aggregate_range', 'Aggregate/FAV path', 'Prysm AggregateVerify range dispatch'),
    ('vms8_route.o', 'avxpos4_ref_pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec.part.0', 'Aggregate/FAV path', 'aggregate pairing accumulation (body)'),
    ('verify.o', 'avxpos4_single_verify_pk_in_g1', 'Single/FAV verify', 'Prysm Verify'),
    ('verify.o', 'avxpos4_fast_aggregate_verify_pk_in_g1', 'Single/FAV verify', 'Prysm FastAggregateVerify'),
    ('vms8_route.o', 'avxpos4_ref_miller_loop_mav_scheduled_vec', 'Miller scheduling', 'route adapter'),
    ('pairing.o', 'avxpos4_miller_loop_n', 'Miller scheduling', 'infinity filter + 64-term blocks'),
    ('pairing_r52_schedule.o', 'r52_miller_scheduled', 'Miller scheduling', 'public n-indexed schedule table (host profile)'),
    ('pairing_r52_wide8.o', 'r52_miller_8', 'Miller loop', '8-lane Miller loop'),
    ('pairing_r52_wide4.o', 'r52_miller_4', 'Miller loop', '4-lane Miller loop'),
    ('pairing_r52_wide2.o', 'r52_miller_2', 'Miller loop', '2-lane Miller loop'),
    ('pairing_r52_miller.o', 'r52_miller_narrow', 'Miller loop', 'n<=3 Miller loop'),
    ('pairing_r52_finalexp.o', 'r52_fp12_final_exp', 'Final exponentiation', 'fixed exponent chain'),
    ('pairing.o', 'avxpos4_fp12_finalverify', 'Final exponentiation', 'final exp + is_one'),
    ('hash8_boundary.o', 'avxpos4_hash_to_g2_8x_mode', 'Hash-to-G2', '8-lane'),
    ('hash4_boundary.o', 'avxpos4_hash_to_g2_4x', 'Hash-to-G2', '4-lane'),
    ('hash2_boundary.o', 'avxpos4_hash_to_g2_2x', 'Hash-to-G2', '2-lane'),
    ('hash1_boundary.o', 'avxpos4_hash_to_g2_1x_mode', 'Hash-to-G2', '1-lane'),
    ('subgroup8.o', 'avxpos4_p1_affines_groupcheck_batch8', 'Subgroup check', 'G1 8-lane'),
    ('subgroup4.o', 'avxpos4_p1_affines_groupcheck_batch4', 'Subgroup check', 'G1 4-lane'),
    ('subgroup2.o', 'avxpos4_p1_affines_groupcheck_batch2', 'Subgroup check', 'G1 2-lane'),
    ('subgroup1.o', 'avxpos4_p1_affine_groupcheck1', 'Subgroup check', 'G1 1-lane'),
    ('subgroup8.o', 'avxpos4_p2_affines_groupcheck_batch8', 'Subgroup check', 'G2 8-lane'),
    ('subgroup4.o', 'avxpos4_p2_affines_groupcheck_batch4', 'Subgroup check', 'G2 4-lane'),
    ('subgroup2.o', 'avxpos4_p2_affines_groupcheck_batch2', 'Subgroup check', 'G2 2-lane'),
    ('subgroup1.o', 'avxpos4_p2_affine_groupcheck1', 'Subgroup check', 'G2 1-lane'),
    ('decompress8.o', 'avxpos4_p2s_uncompress_batch8_v8x', 'Compressed input decode', 'G2 8-lane wrapper'),
    ('decompress8.o', 'avxpos4_r52_g2_uncompress8', 'Compressed input decode', 'G2 8-lane'),
    ('decompress4.o', 'avxpos4_p2s_uncompress_batch4_v4x', 'Compressed input decode', 'G2 4-lane wrapper'),
    ('decompress4.o', 'avxpos4_r52_g2_uncompress4', 'Compressed input decode', 'G2 4-lane'),
    ('decompress2.o', 'avxpos4_p2s_uncompress_batch2_v2x', 'Compressed input decode', 'G2 2-lane wrapper'),
    ('decompress2.o', 'avxpos4_r52_g2_uncompress2', 'Compressed input decode', 'G2 2-lane'),
    # coefficient scalar multiplication: entry points used by the VMS route, and the core kernels
    ('pmul8_boundary.o', 'avxpos4_p1_affine_pmul8', 'Scalar multiplication (coefficients)', 'G1 8-lane entry (n=5..8)'),
    ('pmul4_boundary.o', 'avxpos4_p1_affine_pmul4', 'Scalar multiplication (coefficients)', 'G1 4-lane entry (n=3,4; 5=4+1 on Intel)'),
    ('pmul2_boundary.o', 'avxpos4_p1_affine_pmul2_mode', 'Scalar multiplication (coefficients)', 'G1 2-lane entry'),
    ('frontend1_compat.o', 'avxpos4_p1_affine_pmul1_compat', 'Scalar multiplication (coefficients)', 'G1 1-lane entry'),
    ('weighted_sum8.o', 'avxpos4_p2_affine_pmul_sum8_mode', 'Scalar multiplication (coefficients)', 'G2 8-lane weighted sum (n=7,8)'),
    ('weighted_sum4.o', 'avxpos4_p2_affine_pmul_sum4', 'Scalar multiplication (coefficients)', 'G2 4-lane weighted sum (n=3..6)'),
    ('weighted_sum2.o', 'avxpos4_p2_affine_pmul_sum2_mode', 'Scalar multiplication (coefficients)', 'G2 2-lane weighted sum (n=2,6)'),
    ('pmul2_boundary.o', 'avxpos4_p2_affine_pmul2_mode', 'Scalar multiplication (coefficients)', 'G2 2-lane'),
    ('frontend1_compat.o', 'avxpos4_p2_affine_pmul1_compat', 'Scalar multiplication (coefficients)', 'G2 1-lane entry (n=1,5)'),
    ('pmul8.o', 'avxpos4_r52_g1_pmul8_window', 'Scalar multiplication (coefficients)', 'G1 8-lane windowed kernel'),
    ('pmul8.o', 'avxpos4_r52_g2_pmul8_window', 'Scalar multiplication (coefficients)', 'G2 8-lane windowed kernel'),
    ('pmul4.o', 'avxpos4_r52_g1_pmul4_mode', 'Scalar multiplication (coefficients)', 'G1 4-lane windowed kernel'),
    ('pmul4.o', 'avxpos4_r52_g2_pmul4_mode', 'Scalar multiplication (coefficients)', 'G2 4-lane windowed kernel'),
    ('pmul2.o', 'avxpos4_r52_g1_pmul2_mode', 'Scalar multiplication (coefficients)', 'G1 2-lane windowed kernel'),
    ('pmul2.o', 'avxpos4_r52_g2_pmul2_mode', 'Scalar multiplication (coefficients)', 'G2 2-lane windowed kernel'),
    ('pmul1.o', 'avxpos4_r52_g1_pmul1_mode', 'Scalar multiplication (coefficients)', 'G1 1-lane windowed kernel'),
    ('pmul1.o', 'avxpos4_r52_g2_pmul1_mode', 'Scalar multiplication (coefficients)', 'G2 1-lane windowed kernel'),
    ('pmul8.o', 'recode', 'Scalar multiplication (coefficients)', '8-lane signed-window recoding (only reader of coefficient bytes)'),
    ('pmul4.o', 'recode', 'Scalar multiplication (coefficients)', '4-lane recoding'),
    ('pmul2.o', 'recode', 'Scalar multiplication (coefficients)', '2-lane recoding'),
    ('pmul1.o', 'recode', 'Scalar multiplication (coefficients)', '1-lane recoding'),
    ('pmul8.o', 'gather.constprop.1', 'Scalar multiplication (coefficients)', '8-lane G1 table gather (masked full scan)'),
    ('pmul8.o', 'gather.constprop.0', 'Scalar multiplication (coefficients)', '8-lane G2 table gather (masked full scan)'),
    ('pmul4.o', 'gather_g1', 'Scalar multiplication (coefficients)', '4-lane G1 gather'),
    ('pmul4.o', 'gather_g2', 'Scalar multiplication (coefficients)', '4-lane G2 gather'),
    ('pmul2.o', 'gather_g1', 'Scalar multiplication (coefficients)', '2-lane G1 gather'),
    ('pmul2.o', 'gather_g2', 'Scalar multiplication (coefficients)', '2-lane G2 gather'),
    ('pmul1.o', 'gather_g1', 'Scalar multiplication (coefficients)', '1-lane G1 gather'),
    ('pmul1.o', 'gather_g2', 'Scalar multiplication (coefficients)', '1-lane G2 gather'),
]

FLAG_RE = re.compile(r'^(cmp|test|sub|add|and|or|xor|dec|inc|kortest|ktest|bt[csr]?|neg|sh[lr]|sa[lr]|vptest|vucomis|vcomis|ptest)')


def branch_lines(f):
    ins = f['insns']; out = []
    for n, i in enumerate(ins):
        if not A.BRANCH_RE.match(i['mnem']):
            continue
        fs = ''
        if i['mnem'] != 'jmp':
            j = n - 1
            # shrx/shlx/sarx (BMI2) do not write flags
            while j >= 0 and (not FLAG_RE.match(ins[j]['mnem']) or ins[j]['mnem'] in ('shrx', 'shlx', 'sarx')):
                j -= 1
            fs = ins[j]['text'] if j >= 0 else '?'
        out.append('%6s  %-8s %-48s  ; flags: %s' % (i['off'], i['mnem'], i['ops'][:48], fs[:80]))
    return out


def key(obj, fn):
    return obj + ':' + fn


os.makedirs(os.path.join(OUT, 'branches'), exist_ok=True)
with open(os.path.join(OUT, 'function_summary.tsv'), 'w') as t:
    t.write('object\tfunction\tclass\tstatus\tinsns\tbranch_like(j*,loop,jrcxz,cmov*,set*)\tcond_jumps\tuncond_jmp\tcmov_set\tindexed_mem_operands\tnotes\n')
    for obj, fn, cls, notes in AUDIT:
        k = key(obj, fn)
        if k not in F:
            t.write('%s\t%s\t%s\tMISSING\t0\t0\t0\t0\t0\t0\t%s\n' % (obj, fn, cls, notes)); continue
        s = A.summarize(F[k])
        t.write('%s\t%s\t%s\tOK\t%d\t%d\t%d\t%d\t%d\t%d\t%s\n' % (obj, fn, cls, s['n_insns'], s['n_branchlike'], s['n_cond'], s['n_jmp'], s['n_select'], s['n_indexed_mem'], notes))
        with open(os.path.join(OUT, 'branches', obj.replace('.o', '') + '__' + fn + '.branches'), 'w') as b:
            b.write('\n'.join(branch_lines(F[k])) + '\n')
            idx = s['indexed']
            if idx:
                b.write('\n# indexed memory operands ([base+index*scale], excluding lea/nop/rip)\n')
                for i in idx:
                    b.write('%6s  %s\n' % (i['off'], i['text'][:100]))

# ---- call-graph closure of the coefficient-consuming entry points (plus the registry-selected point kernels) ----
ROOTS = ['avxpos4_p1_affine_pmul8', 'avxpos4_p1_affine_pmul4', 'avxpos4_p1_affine_pmul2', 'avxpos4_p1_affine_pmul1_compat',
         'avxpos4_p2_affine_pmul_sum8', 'avxpos4_p2_affine_pmul_sum4', 'avxpos4_p2_affine_pmul_sum2', 'avxpos4_p2_affine_pmul2',
         'avxpos4_p2_affine_pmul1_compat']
# Indirect calls in pmul*() go through *_select(...)->run; these are the entries of the selection tables
# (src/jacobian8_api.c, src/jacobian8_add_api.c, src/point4_api.c, src/point2_api.c, src/point1_api.c).
SELECTED = ['avxpos4_r52_g1_jac8_add_unified_sop2_product_comba_separate', 'avxpos4_r52_g1_jac8_double_double_sop1_product_comba_separate',
            'avxpos4_r52_g1_jac8_unequal_add_sop1_product_os_interleaved', 'avxpos4_r52_g2_jac8_add_unified_sop2_outer_karatsuba_comba_separate',
            'avxpos4_r52_g2_jac8_double_double_sop1_outer_karatsuba_comba_separate', 'avxpos4_r52_g2_jac8_unequal_add_sop1_outer_karatsuba_comba_separate',
            'avxpos4_r52_g1_4_g1vl_comba_unified_sop2', 'avxpos4_r52_g1_4_g1vl_comba_double_sop1', 'avxpos4_r52_g1_4_g1vl_comba_add_sop1',
            'avxpos4_r52_g2_4_g2packed_os_unified_sop2', 'avxpos4_r52_g2_4_g2packed_os_double_sop1', 'avxpos4_r52_g2_4_g2packed_os_add_sop1',
            'avxpos4_r52_g1_2_g1fused_comba_fused_unified', 'avxpos4_r52_g1_2_g1fused_comba_fused_sop1', 'avxpos4_r52_g1_2_g1fused_comba_fused_unequal_zsum',
            'avxpos4_r52_g2_2_g2fused_os_fused_unified', 'avxpos4_r52_g2_2_g2fused_os_fused_sop1', 'avxpos4_r52_g2_2_g2fused_os_fused_unequal_zsum',
            'avxpos4_r52_g1_1_g1compact_comba_quad_unified', 'avxpos4_r52_g1_1_g1compact_comba_quad_double_direct', 'avxpos4_r52_g1_1_g1quad_comba_quad_unequal',
            'avxpos4_r52_g2_1_g2quad_comba_quad_unified', 'avxpos4_r52_g2_1_g2fused_comba_fused_sop1', 'avxpos4_r52_g2_1_g2fused_comba_fused_unequal_zsum']
seen = []; todo = []; ext = set()
for r in ROOTS + SELECTED:
    todo += byname.get(r, [])
while todo:
    k = todo.pop(0)
    if k in seen:
        continue
    seen.append(k)
    f = F[k]
    for c in A.summarize(f)['calls']:
        nm = c[6:] if c.startswith('.text.') else c
        ks = [x for x in byname.get(nm, []) if F[x]['obj'] == f['obj']] or byname.get(nm, [])
        if not ks:
            ext.add(nm)
        todo += ks
V2G = re.compile(r'^(kortest\w*|ktest\w*|vptest\w*|ptest|vpmovmskb|vmovmskp\w|movmskp\w|pmovmskb|vpextr\w|pextr\w|vcomis\w|vucomis\w)$')
tot = collections.Counter()
with open(os.path.join(OUT, 'coefficient_closure.tsv'), 'w') as t, \
     open(os.path.join(OUT, 'coefficient_closure_branches.txt'), 'w') as bl, \
     open(os.path.join(OUT, 'coefficient_closure_indexed.txt'), 'w') as il, \
     open(os.path.join(OUT, 'vector_to_gpr_in_closure.txt'), 'w') as vl:
    t.write('object:function\tinsns\tcond_jumps\tcmov_set\tindexed_mem\tindirect_calls\n')
    for k in seen:
        f = F[k]; s = A.summarize(f)
        t.write('%s\t%d\t%d\t%d\t%d\t%d\n' % (k, s['n_insns'], s['n_cond'], s['n_select'], s['n_indexed_mem'], len(s['indirect'])))
        tot['functions'] += 1; tot['cond'] += s['n_cond']; tot['sel'] += s['n_select']; tot['idx'] += s['n_indexed_mem']
        tot['with_branchlike'] += 1 if (s['n_cond'] or s['n_select']) else 0
        lines = [l for l in branch_lines(f) if ' jmp ' not in l]
        if lines:
            bl.write('===== %s\n%s\n' % (k, '\n'.join(lines)))
        if s['indexed']:
            il.write('===== %s\n%s\n' % (k, '\n'.join('%6s  %s' % (i['off'], i['text'][:100]) for i in s['indexed'])))
        for i in f['insns']:
            m, ops = i['mnem'], i['ops']
            hit = V2G.match(m) or (m.startswith('kmov') and re.match(r'^(e|r)?[a-z0-9]+,k[0-7]$', ops)) or \
                (m in ('vmovq', 'movq', 'vmovd', 'movd') and re.match(r'^(r[a-z0-9]+|e[a-z]+),[xy]mm', ops))
            if hit:
                vl.write('%s %s %s\n' % (k, i['off'], i['text'][:90]))
    t.write('# TOTAL functions=%d with_branch_like=%d cond_jumps=%d cmov_set=%d indexed_mem=%d\n' % (tot['functions'], tot['with_branchlike'], tot['cond'], tot['sel'], tot['idx']))
    t.write('# EXTERNAL (BLST/libc): %s\n' % ' '.join(sorted(ext)))

# ---- generated arithmetic objects: expect zero branch-like instructions and zero indexed addressing ----
GEN = re.compile(r'^(r5[12]_fp|point8_r5|jacobian8_(add_)?r5|point[124]_(g1|g2|fused|boundary_fp)|point4_fused)')
agg = collections.defaultdict(lambda: collections.Counter())
for k, f in F.items():
    if GEN.match(f['obj']):
        s = A.summarize(f); a = agg[f['obj']]
        a['functions'] += 1; a['branch_like'] += s['n_branchlike']; a['cond'] += s['n_cond']; a['sel'] += s['n_select']; a['idx'] += s['n_indexed_mem']
with open(os.path.join(OUT, 'generated_kernels.tsv'), 'w') as t:
    t.write('object\tfunctions\tbranch_like\tcond_jumps\tcmov_set\tindexed_mem\n')
    T = collections.Counter()
    for o in sorted(agg):
        a = agg[o]; T.update(a)
        t.write('%s\t%d\t%d\t%d\t%d\t%d\n' % (o, a['functions'], a['branch_like'], a['cond'], a['sel'], a['idx']))
    t.write('TOTAL(%d objects)\t%d\t%d\t%d\t%d\t%d\n' % (len(agg), T['functions'], T['branch_like'], T['cond'], T['sel'], T['idx']))

# ---- BLST functions reached by coefficient-weighted points downstream ----
with open(os.path.join(OUT, 'blst_downstream.tsv'), 'w') as t:
    t.write('object:function\tinsns\tcond_jumps\tcmov_set\tcalls\n')
    for nm in ['blst_p2_add_or_double', 'POINTonE2_dadd', 'blst_p1s_to_affine', 'reciprocal_fp', 'blst_p1_affine_is_inf',
               'blst_p2_affine_is_inf', 'vec_is_zero_16x', 'vec_select_48', 'vec_select_96', 'vec_select_288']:
        for k, f in B.items():
            if f['name'] == nm:
                s = A.summarize(f)
                t.write('%s\t%d\t%d\t%d\t%s\n' % (k, s['n_insns'], s['n_cond'], s['n_select'], ' '.join(sorted(set(s['calls'])))))
                with open(os.path.join(OUT, 'branches', 'libblst__' + nm + '.branches'), 'w') as b:
                    b.write('\n'.join(branch_lines(f)) + '\n')
print('done', dict(tot))
