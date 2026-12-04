#!/usr/bin/env python3
"""Generate isolated VMS stage replacements, retaining historical controls."""
import argparse
import hashlib
import json
from pathlib import Path
import re

from gen_kernels import write

PMUL4_DIGESTS={1: '4b8af37868367837ec6e86add101c989b53ae2c76561582d924583b6c2ed8809', 2: '3e5b22097dcf5fa2a340dcb90100329dc4e4550ff5d1c298bd515a44d1d8e45d'}

PMUL2_DIGESTS={1:'999e90f7ca4c7d5699d4922d627b12af021a5b4f5a013d0a405c158301010f1a',2:'2ebd6bd56a57256dcbc8c4c2a42361ad56b8a5aa31ff54277b4fbbd76e9cbe41'}

def frontend1(result):
    """Replace only the mixed route's genuine singleton stage calls."""
    def edit(name,old,new,flag):
        nonlocal result
        pattern=rf'((?:static )?(?:BLST_ERROR|void) {name}\([^;{{}}]*?\)\n)\{{(.*?)\n\}}'
        match=re.search(pattern,result,re.S);assert match,name
        body=match[2];assert body.count(old)==1,(name,old)
        replacement=(f'#if defined(AVXPOS4_VMS_NEW_FRONTEND1) && AVXPOS4_FRONTEND1_{flag}\n'
                     +new+'\n#else\n'+old+'\n#endif')
        body=body.replace(old,replacement)
        result=result[:match.start()]+match[1]+'{'+body+'\n}'+result[match.end():]
    edit('pk_subgroup_check_select',
         '            blst_p1 p[1];\n            blst_p1_from_affine_local(p, PK);\n            ret = groupcheck_g1_vec(p) ? BLST_SUCCESS : BLST_POINT_NOT_IN_GROUP;',
         '            ret = avxpos4_p1_affine_groupcheck1_compat(PK) ? BLST_SUCCESS : BLST_POINT_NOT_IN_GROUP;',
         'SUBGROUP_G1')
    edit('sig_subgroup_check_select',
         '        blst_p2 p[1];\n        blst_p2_from_affine_local(p, sig + i);\n        if (!groupcheck_g2_vec(p))',
         '        if (!avxpos4_p2_affine_groupcheck1_compat(sig + i))','SUBGROUP_G2')
    edit('pk_scalar_mul_select_to_jacobian',
         '        blst_p1_from_affine_local(out, PK);\n        scalar_mul_p1_single((POINTonE13 *)out,\n                             (const POINTonE13 *)out,\n                             scalars64, 64);',
         '        avxpos4_p1_affine_pmul1_compat(out, PK, scalars64, 64);','PMUL_G1')
    # case5 exists in both the early sum4 fragment and the switch fallback.
    edit('sig_scalar_accumulate_select',
         '            blst_p2_from_affine_local(sig_jac, sig+4);\n            scalar_mul_p2_single((POINTonE23 *)sig_jac, (const POINTonE23 *)sig_jac, scalars64+32, 64);',
         '            avxpos4_p2_affine_pmul1_compat(sig_jac, sig+4, scalars64+32, 64);','PMUL_G2')
    edit('sig_scalar_accumulate_select',
         '        blst_p2_from_affine_local(sig_jac + 4, sig + 4);\n        scalar_mul_p2_single((POINTonE23 *)(sig_jac + 4),\n                             (const POINTonE23 *)(sig_jac + 4),\n                             scalars64 + 4 * 8, 64);',
         '        avxpos4_p2_affine_pmul1_compat(sig_jac + 4, sig + 4, scalars64 + 4 * 8, 64);','PMUL_G2')
    edit('sig_scalar_accumulate_select',
         '            blst_p2_from_affine_local(sig_jac, sig + i);\n            scalar_mul_p2_single((POINTonE23 *)sig_jac,\n                                 (const POINTonE23 *)sig_jac,\n                                 scalars64 + i * 8, 64);',
         '            avxpos4_p2_affine_pmul1_compat(sig_jac, sig + i, scalars64 + i * 8, 64);','PMUL_G2')
    for suffix in (' + 4, msg8[4]', ', msg8[0]'):
        old='            hash_to_g2_vec(H_jac'+suffix+', 32, DST, c->DST_len, NULL, 0);'
        edit('hash_to_g2_msg32_select',old,old.replace('hash_to_g2_vec','avxpos4_hash_to_g2_1x'),'HASH')
    # AggregateVerify singleton/two-message tails (bridge4 range entry).
    edit('PAIRING_Aggregate_PK_in_G1_vec',
         '            hash_to_g2_vec(H, msg, msg_len, DST, ctx->DST_len, aug, aug_len);',
         '            avxpos4_hash_to_g2_1x((blst_p2 *)H, msg, msg_len, DST, ctx->DST_len, aug, aug_len);','HASH')
    edit('pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec',
         '            for (j = 0; j < 2; j++)\n                hash_to_g2_vec(H_jac + j, msg2[j], 32, DST, c->DST_len, NULL, 0);',
         '            avxpos4_hash_to_g2_2x(H_jac, msg2, msg_len2, DST, c->DST_len, NULL, NULL);','HASH')
    edit('pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec',
         '            hash_to_g2_vec(H_jac, msg, 32, DST, c->DST_len, NULL, 0);',
         '            avxpos4_hash_to_g2_1x(H_jac, msg, 32, DST, c->DST_len, NULL, 0);','HASH')
    return result

def backend_final(result):
    """Only the final mixed route retains native state across stages."""
    name='pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec'
    match=re.search(rf'(BLST_ERROR {name}\([^;{{}}]*?\)\n)\{{(.*?)\n\}}',result,re.S)
    assert match
    body=match[2]
    start=body.index('            er = compressed_sig_uncompress_select(')
    end=body.index('            er = hash_to_g2_msg32_select(',start)
    old=body[start:end]
    fused='''#if defined(AVXPOS4_VMS_NATIVE_FRONTEND)
            blst_p2 native_sum;
            er = avxpos4_vms_native_frontend(P_jac + base,&native_sum,
                    PK + off,pk_grpchk,sigs96 + off*96,sig_grpchk,
                    scalars64 + off*8,ncase,AVXPOS4_OPT_PMUL_SUM8);
            if (er != BLST_SUCCESS)
                return er;
            if (c->ctrl & AGGR_SIGN_SET)
                p2_add_assign_dadd(&c->AggrSign.e2,(const POINTonE23 *)&native_sum);
            else
            {
                c->ctrl |= AGGR_SIGN_SET;
                vec_copy(&c->AggrSign.e2,&native_sum,sizeof(native_sum));
            }
#else
'''+old+'''#endif

'''
    body=body[:start]+fused+body[end:]
    old='''            er = pk_scalar_mul_select_to_jacobian(P_jac + base, PK + off, scalars64 + off * 8, ncase);
            if (er != BLST_SUCCESS)
                return er;'''
    assert body.count(old)==1
    body=body.replace(old,'#ifndef AVXPOS4_VMS_NATIVE_FRONTEND\n'+old+'\n#endif')
    result=result[:match.start()]+match[1]+'{'+body+'\n}'+result[match.end():]
    match=re.search(r'(static BLST_ERROR sig_scalar_accumulate_select\([^;{}]*?\)\n)\{(.*?)\n\}',result,re.S)
    assert match
    body=match[2];marker='/* Inserted before the four-point fragment;'
    assert body.count(marker)==1
    fragment=(Path(__file__).resolve().parents[1]/'src/vms8_sum_fragment.h').read_text()
    body=body.replace(marker,fragment+'\n'+marker)
    return result[:match.start()]+match[1]+'{'+body+'\n}'+result[match.end():]

def hash_affine_chunk(result):
    """Keep subbatch hash order, defer only RO normalization to chunk end."""
    guard='AVXPOS4_OPT_HASH_AFFINE_CHUNK && AVXPOS4_OPT_BATCH_HASH_AFFINE && defined(AVXPOS4_VMS_BACKEND_FINAL)'
    pattern=r'(static BLST_ERROR hash_to_g2_msg32_select\([^;{}]*?\)\n)\{(.*?)\n\}'
    match=re.search(pattern,result,re.S);assert match
    # Retain the original helper, including encode, for every historical route.
    signature=match[1].replace('hash_to_g2_msg32_select','hash_to_g2_msg32_jacobian').replace('blst_p2_affine H_aff[8]','blst_p2 H_jac[8]')
    body=match[2].replace('    blst_p2 H_jac[8];\n','')
    body=body[:body.index('#if AVXPOS4_OPT_BATCH_HASH_AFFINE')]+'    return BLST_SUCCESS;'
    result=result[:match.end()]+'\n\n#if '+guard+'\n'+signature+'{'+body+'\n}\n#endif'+result[match.end():]
    name='pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec'
    loop=re.search(rf'(BLST_ERROR {name}\([^;{{}}]*?\)\n)\{{(.*?)\n\}}',result,re.S)
    assert loop
    prefix,suffix=result[:loop.start()],result[loop.end():]
    result=loop[0]
    old='        blst_p2_affine H_aff[MLOOP_8XN_CHUNK];'
    assert result.count(old)==1
    result=result.replace(old,old+'\n#if '+guard+'''
        /* The final padded hash subbatch can write up to seven extra points.
         * Keep input/output disjoint: BLST uses affine output as scratch. */
        blst_p2 H_jac[MLOOP_8XN_CHUNK+7];
#endif''')
    old='            er = hash_to_g2_msg32_select(c, H_aff + base, msgs32 + off * 32, ncase);'
    assert result.count(old)==1
    result=result.replace(old,'#if '+guard+'''
            if (c->ctrl & AGGR_HASH_OR_ENCODE)
                er = hash_to_g2_msg32_jacobian(c, H_jac + base, msgs32 + off * 32, ncase);
            else
#endif
'''+old)
    old='        p1_jacobian_batch_to_affine(P_aff, P_jac, take);'
    assert result.count(old)==1
    result=result.replace(old,'#if '+guard+'''
        if (c->ctrl & AGGR_HASH_OR_ENCODE)
        {
            const blst_p2 *points[MLOOP_8XN_CHUNK];
            for (size_t j = 0; j < take; ++j)
                points[j] = H_jac + j;
            blst_p2s_to_affine(H_aff, points, take);
        }
#endif
'''+old)
    return prefix+result+suffix

def transform(source):
    result = source
    for group in (1, 2):
        pattern = rf"(static bool_t groupcheck_g{group}_affines_batch8\(const POINTonE{group}3_affine in\[8\]\)\n)\{{.*?\n\}}"
        match = re.search(pattern, result, re.S)
        assert match and result.count(f"static bool_t groupcheck_g{group}_affines_batch8(") == 1
        # Fail closed if the reference wrapper changes, rather than silently
        # replacing a stage whose input/output or infinity semantics changed.
        expected = (f"{match[1]}{{\n"
                    f"    pointe{group}_8x vin;\n"
                    "    __mmask8 subgroup_mask;\n    __mmask8 inf_mask;\n\n"
                    f"    p{group}_affine_batch8_to_vec8x(&vin, in);\n"
                    f"    subgroup_mask = subgroup_test_g{group}_pointe{group}_v8x(&vin);\n"
                    f"    inf_mask = pointe{group}_v8x_is_inf_mask(&vin);\n"
                    "    return (bool_t)((subgroup_mask & (__mmask8)(~inf_mask)) == 0xFF);\n}")
        assert match[0] == expected, f"Reference G{group} affine wrapper changed"
        replacement = (match[1]+"{\n"
                       f"    return avxpos4_p{group}_affines_groupcheck_batch8((const blst_p{group}_affine *)in, 8);\n}}")
        result = result[:match.start()] + replacement + result[match.end():]
    for group in (1,2):
        name=f'scalar_mul_p{group}_affine_batch8_to_jacobian'
        pattern=rf'(static void {name}\(blst_p{group} out\[8\],\n[^;{{}}]*?size_t nbits\)\n)\{{(.*?)\n\}}'
        matches=list(re.finditer(pattern,result,re.S))
        assert len(matches)==1, name
        match=matches[0]
        # Match only the actual definition (the earlier prototype has a
        # semicolon after its closing parenthesis).
        body=match[2]
        expected_digest={1:'9eb87c9bafce2fbe317aa638fffb595472fe7bb6a2a4993793062e54ef4a6933',
                         2:'99d89b224db5f7e520e790566b8af313fd6864dbd076e6fde0ad0b0939467730'}
        assert hashlib.sha256(body.encode()).hexdigest()==expected_digest[group], f'Reference G{group} pmul wrapper changed'
        assert body.count(f'pointe{group}_v8x_mult_w5(&vout, &vin, scalars, nbits);')==1
        assert body.count(f'p{group}_affine_batch8_to_vec8x(&vin, in);')==1
        assert body.count('if (nbits == 0)')==1
        assert len(body.splitlines())<25 and 'static ' not in body
        replacement=(match[1]+'{\n#ifdef AVXPOS4_VMS8_NEW_PMUL\n'
            '    if (nbits != 0) {\n'
            f'        (void)avxpos4_p{group}_affine_pmul8(out, in, scalars, nbits);\n'
            '        return;\n    }\n#endif'+body+'\n}')
        result=result[:match.start()]+replacement+result[match.end():]
    # Four-point frontend replacements are isolated from every historical
    # stage control, including the immediately preceding full mixed route.
    for group in (1,2):
        pattern=rf'(static bool_t groupcheck_g{group}_affines_batch4\(const POINTonE{group}3_affine in\[4\]\)\n)\{{(.*?)\n\}}'
        match=re.search(pattern,result,re.S);assert match
        expected=(f'\n    blst_p{group} p[4];\n    uint8_t out_mask[4];\n\n'
                  f'    p{group}_affine_batch4_to_jacobian(p, (const blst_p{group}_affine *)in);\n'
                  f'    return groupcheck_g{group}_4x(p, out_mask) && mask_all_set_u8(out_mask, 4);')
        assert match[2]==expected
        replacement=(match[1]+'{\n#ifdef AVXPOS4_VMS_NEW_FRONTEND4\n'
                     f'    return avxpos4_p{group}_affines_groupcheck_batch4((const blst_p{group}_affine *)in,4);\n'
                     '#else'+match[2]+'\n#endif\n}')
        result=result[:match.start()]+replacement+result[match.end():]
        name=f'scalar_mul_p{group}_affine_batch4_to_jacobian'
        pattern=rf'(static void {name}\(blst_p{group} out\[4\],\n[^;{{}}]*?size_t nbits\)\n)\{{(.*?)\n\}}'
        matches=list(re.finditer(pattern,result,re.S));assert len(matches)==1
        match=matches[0];body=match[2]
        assert body.count(f'pointe{group}_4x_mult_w5(&vout, &vin, scalars, nbits);')==1
        expected_digest=PMUL4_DIGESTS[group]
        assert hashlib.sha256(body.encode()).hexdigest()==expected_digest
        replacement=(match[1]+'{\n#ifdef AVXPOS4_VMS_NEW_FRONTEND4\n'
                     '    if (nbits != 0) {\n'
                     f'        (void)avxpos4_p{group}_affine_pmul4(out,in,scalars,nbits);\n'
                     '        return;\n    }\n#endif'+body+'\n}')
        result=result[:match.start()]+replacement+result[match.end():]
    # Two-point frontend replacements are isolated from every historical
    # stage control, including the immediately preceding full mixed route.
    for group in (1,2):
        pattern=rf'(static bool_t groupcheck_g{group}_affines_batch2\(const POINTonE{group}3_affine in\[2\]\)\n)\{{(.*?)\n\}}'
        match=re.search(pattern,result,re.S);assert match
        expected=(f'\n    blst_p{group} p[2];\n    uint8_t out_mask[2];\n\n'
                  f'    p{group}_affine_batch2_to_jacobian(p, (const blst_p{group}_affine *)in);\n'
                  f'    return groupcheck_g{group}_2x(p, out_mask) && mask_all_set_u8(out_mask, 2);')
        assert match[2]==expected
        replacement=(match[1]+'{\n#ifdef AVXPOS4_VMS_NEW_FRONTEND2\n'
                     f'    return avxpos4_p{group}_affines_groupcheck_batch2((const blst_p{group}_affine *)in,2);\n'
                     '#else'+match[2]+'\n#endif\n}')
        result=result[:match.start()]+replacement+result[match.end():]
        name=f'scalar_mul_p{group}_affine_batch2_to_jacobian'
        pattern=rf'(static void {name}\(blst_p{group} out\[2\],\n[^;{{}}]*?size_t nbits\)\n)\{{(.*?)\n\}}'
        matches=list(re.finditer(pattern,result,re.S));assert len(matches)==1
        match=matches[0];body=match[2]
        assert body.count(f'pointe{group}_2x_mult_w5(&vout, &vin, scalars, nbits);')==1
        expected_digest=PMUL2_DIGESTS[group]
        assert hashlib.sha256(body.encode()).hexdigest()==expected_digest
        replacement=(match[1]+'{\n#ifdef AVXPOS4_VMS_NEW_FRONTEND2\n'
                     '    if (nbits != 0) {\n'
                     f'        (void)avxpos4_p{group}_affine_pmul2(out,in,scalars,nbits);\n'
                     '        return;\n    }\n#endif'+body+'\n}')
        result=result[:match.start()]+replacement+result[match.end():]
    for name,code in [
        ('p2_add_assign_dadd','    blst_p2_add_or_double((blst_p2 *)acc,(const blst_p2 *)acc,(const blst_p2 *)addend,NULL);'),
        ('p2_sum_jacobian_dadd','    /* All callers pass n>=1, as required by the original helper. */\n    blst_p2 sum;\n    memcpy(&sum,in,sizeof(sum));\n    for (size_t i=1;i<n;++i)\n        blst_p2_add_or_double(&sum,&sum,(const blst_p2 *)(in+i),NULL);\n    memcpy(out,&sum,sizeof(sum));')]:
        match=re.search(rf'(static inline void {name}\([^;{{}}]*?\)\n)\{{(.*?)\n\}}',result,re.S);assert match
        assert 'pointe2_dadd_v3' in match[2]
        replacement=match[1]+'{\n#ifdef AVXPOS4_VMS_NEW_FRONTEND4\n'+code+'\n#else'+match[2]+'\n#endif\n}'
        result=result[:match.start()]+replacement+result[match.end():]
    original='            size_t ncase = select_fused_batch_case(take - base);'
    assert result.count(original)==1
    result=result.replace(original,'#ifdef AVXPOS4_VMS2_ONLY\n            size_t ncase = take-base<2?take-base:2;\n#elif defined(AVXPOS4_VMS4_ONLY)\n            size_t ncase = take-base<4?take-base:4;\n#else\n'+original+'\n#endif')
    original = """            if (pk_grpchk)
            {
                er = pk_subgroup_check_select(PK + off, ncase);"""
    assert result.count(original)==1
    result=result.replace(original,"""            if (pk_grpchk)
            {
#ifdef AVXPOS4_VMS2_ONLY
                /* Newly split odd tails previously used finite-only batch predicates. */
                if (ncase == 1 && ((take % 8) == 3 || (take % 8) == 5 || (take % 8) == 7))
                    er = avxpos4_p1_affines_groupcheck_batch2(PK + off,1)
                        ? BLST_SUCCESS : BLST_POINT_NOT_IN_GROUP;
                else
#endif
#ifdef AVXPOS4_VMS4_ONLY
                /* A five-item tail used the new finite-only 8x predicate.
                 * After splitting 4+1, retain that predicate via its 4x
                 * counterpart instead of the old scalar sentinel/chain.
                 * Existing one/two-item tails retain the old path. */
                if (ncase == 1 && (take % 8) == 5)
                    er = avxpos4_p1_affines_groupcheck_batch4(PK + off,1)
                        ? BLST_SUCCESS : BLST_POINT_NOT_IN_GROUP;
                else
#endif
                er = pk_subgroup_check_select(PK + off, ncase);""")
    original = "                er = sig_subgroup_check_select(sig_aff, ncase);"
    assert result.count(original)==1
    result=result.replace(original,"""#ifdef AVXPOS4_VMS2_ONLY
                if (ncase == 1 && ((take % 8) == 3 || (take % 8) == 5 || (take % 8) == 7))
                    er = avxpos4_p2_affines_groupcheck_batch2(sig_aff,1)
                        ? BLST_SUCCESS : BLST_POINT_NOT_IN_GROUP;
                else
#endif
"""+original)
    # Only the actual two-item compressed-signature dispatch replaces the
    # two scalar decompressions; genuine singleton decoding stays scalar.
    match=re.search(r'(static BLST_ERROR compressed_sig_uncompress_select\([^;{}]*?\)\n)\{(.*?)\n\}',result,re.S);assert match
    body=match[2];original='    case 2:\n    case 1:';assert body.count(original)==1
    body=body.replace(original,'    case 2:\n#ifdef AVXPOS4_VMS_NEW_FRONTEND2\n        return avxpos4_p2s_uncompress_batch2_v2x(out,sigs96,2) ? BLST_SUCCESS : BLST_BAD_ENCODING;\n#endif\n    case 1:')
    result=result[:match.start()]+match[1]+'{'+body+'\n}'+result[match.end():]
    match=re.search(r'(static BLST_ERROR sig_scalar_accumulate_select\([^;{}]*?\)\n)\{(.*?)\n\}',result,re.S);assert match
    body=match[2];marker='    switch (ncase)';assert body.count(marker)==1
    fused=(Path(__file__).resolve().parents[1]/'src/vms4_sum_fragment.h').read_text().rstrip()+'\n\n'
    fused2=(Path(__file__).resolve().parents[1]/'src/vms2_sum_fragment.h').read_text().rstrip()+'\n\n'
    body=body.replace(marker,fused2+fused+marker)
    result=result[:match.start()]+match[1]+'{'+body+'\n}'+result[match.end():]
    # The shared contexts retain canonical R384 GT values for BLST merge/ABI.
    # Only the full route opts into these changes; earlier stage controls keep
    # their exact Miller/finalverify formulas and dispatch.
    prelude = '''
#ifdef AVXPOS4_VMS8_NEW_PAIRING
static void miller_loop_backend_compat(vec384fp12 out,
    const POINTonE23_affine *q, const POINTonE13_affine *p, size_t n)
{
    if (avxpos4_miller_loop_n((blst_fp12 *)out,
            (const blst_p2_affine *)q, (const blst_p1_affine *)p, n))
        vec_zero(out, sizeof(vec384fp12)); /* fail closed at finalverify */
}
/* R48 miller_loop_vec: n==1 runs the fused register-resident loop. */
static void miller_loop_vec_compat(vec384fp12 out,
    const POINTonE23_affine *q, const POINTonE13_affine *p, size_t n)
{
    int failed = n == 1 ?
        avxpos4_miller_loop_1((blst_fp12 *)out,
            (const blst_p2_affine *)q, (const blst_p1_affine *)p) :
        avxpos4_miller_loop_n((blst_fp12 *)out,
            (const blst_p2_affine *)q, (const blst_p1_affine *)p, n);
    if (failed)
        vec_zero(out, sizeof(vec384fp12)); /* fail closed at finalverify */
}
#endif
'''
    assert result.count('#include <stdlib.h>') == 1
    result = result.replace('#include <stdlib.h>', '#include <stdlib.h>\n'+prelude)
    scheduled = re.search(r'(void miller_loop_mav_scheduled_vec\([^;{}]*?\)\n)\{(.*?)\n\}', result, re.S)
    assert scheduled and scheduled[2].count('switch (n)') == 1
    body = scheduled[2]
    replacement = scheduled[1]+'{\n#ifdef AVXPOS4_VMS8_NEW_PAIRING\n    miller_loop_backend_compat(ret, Q, P, n);\n#else'+body+'\n#endif\n}'
    result = result[:scheduled.start()]+replacement+result[scheduled.end():]
    original = '''    if (n == 8)
        miller_loop_n_8x(GT, Q, P);
    else if (n == 4)
        miller_loop_n_4x(GT, Q, P);
    else if (n == 2)
        miller_loop_2x(GT, Q, P);
    else
        miller_loop_n_vec(GT, Q, P, n);'''
    assert result.count(original) == 1
    result = result.replace(original, '#ifdef AVXPOS4_VMS8_NEW_PAIRING\n    miller_loop_backend_compat(GT, Q, P, n);\n#else\n'+original+'\n#endif')
    original = '        mul_fp12(ctx->GT, ctx->GT, addend);'
    assert result.count(original) == 1
    result = result.replace(original, '''    {
#ifdef AVXPOS4_VMS8_NEW_PAIRING
        if (avxpos4_fp12_mul((blst_fp12 *)ctx->GT,
                (const blst_fp12 *)ctx->GT, (const blst_fp12 *)addend))
            vec_zero(ctx->GT, sizeof(ctx->GT));
#else
'''+original+'''
#endif
    }''')
    final = re.search(r'(static bool_t PAIRING_FinalVerify_vec\([^;{}]*?\)\n)\{(.*?)\n\}', result, re.S)
    assert final and final[2].count('miller_loop_vec(') == 2
    body = final[2]
    # Macros are local to this function text, after the original header
    # declarations. Compatibility core_verify functions below stay untouched.
    body = '\n#ifdef AVXPOS4_VMS8_NEW_PAIRING\n#define miller_loop_vec miller_loop_vec_compat\n#endif'+body
    original = '''    conjugate_fp12(GT);
    mul_fp12(GT, GT, ctx->GT);
    final_exp_vec(GT, GT);

    return vec_is_equal(GT[0][0], BLS12_381_Rx.p2, sizeof(GT[0][0])) &
           vec_is_zero(GT[0][1], sizeof(GT) - sizeof(GT[0][0]));'''
    assert body.count(original) == 1
    body = body.replace(original, '''#ifdef AVXPOS4_VMS8_NEW_PAIRING
#undef miller_loop_vec
    return avxpos4_fp12_finalverify((const blst_fp12 *)GT,
                                     (const blst_fp12 *)ctx->GT);
#else
'''+original+'\n#endif')
    result = result[:final.start()]+final[1]+'{'+body+'\n}'+result[final.end():]
    original = '''    for (i = 0; i < ncase; i++)
        blst_p2_to_affine(H_aff + i, H_jac + i);

    return BLST_SUCCESS;
}'''
    assert result.count(original) == 1
    replacement = '''#if AVXPOS4_OPT_BATCH_HASH_AFFINE && defined(AVXPOS4_VMS8_NEW_PAIRING)
    /* RO hash only: preserve the inherited encode path and tail count. */
    if (c->ctrl & AGGR_HASH_OR_ENCODE)
    {
        const blst_p2 *points[8];
        for (i = 0; i < ncase; i++)
            points[i] = H_jac + i;
        blst_p2s_to_affine(H_aff, points, ncase);
    }
    else
#endif
        for (i = 0; i < ncase; i++)
            blst_p2_to_affine(H_aff + i, H_jac + i);

    return BLST_SUCCESS;
}'''
    result = result.replace(original, replacement)
    return measured_tails(hash_affine_chunk(backend_final(frontend1(result))))


def measured_tails(result):
    # Production route only: front-end tail widths re-selected by measurement on the R52 kernels
    # (paper revision, experiment 1c: revision-20261112/exp1-api/parsed/frontend.md). G2 subgroup n=5 -> 4+1 and
    # n=6 -> 4+2; G1 scalar multiplication n=5 -> 4+1; RO hash n=6 -> 4+2. All other widths were measured optimal.
    guard = 'defined(AVXPOS4_VMS_BACKEND_FINAL) && AVXPOS4_OPT_MEASURED_TAILS'
    old = ('    case 7:\n    case 6:\n    case 5:\n        {\n            blst_p2_affine padded[8];\n'
           '            pad_p2_affines_to_8(padded, sig, ncase);')
    assert result.count(old) == 1, 'sig subgroup'
    result = result.replace(old, '#if ' + guard + '''
    case 6:
        ret = (groupcheck_g2_affines_batch4((const POINTonE23_affine *)sig) &&
               groupcheck_g2_affines_batch2((const POINTonE23_affine *)(sig + 4)))
                  ? BLST_SUCCESS
                  : BLST_POINT_NOT_IN_GROUP;
        goto done;
    case 5:
        ret = (groupcheck_g2_affines_batch4((const POINTonE23_affine *)sig) &&
               avxpos4_p2_affine_groupcheck1_compat(sig + 4))
                  ? BLST_SUCCESS
                  : BLST_POINT_NOT_IN_GROUP;
        goto done;
    case 7:
#else
    case 7:
    case 6:
    case 5:
#endif
        {
            blst_p2_affine padded[8];
            pad_p2_affines_to_8(padded, sig, ncase);''')
    old = '    case 7:\n    case 6:\n    case 5:\n        {\n            blst_p1_affine PK_pad[8];'
    assert result.count(old) == 1, 'pk pmul'
    result = result.replace(old, '#if ' + guard + '''
    case 5:
        if (avxpos4_host_profile() != AVXPOS4_HOST_ZEN5) {
            for (i = 0; i < 4; i++)
                scalar_ptrs[i] = scalars64 + i * 8;
            scalar_mul_p1_affine_batch4_to_jacobian(out, PK, scalar_ptrs, 64);
            avxpos4_p1_affine_pmul1_compat(out + 4, PK + 4, scalars64 + 4 * 8, 64);
            return BLST_SUCCESS;
        }
        /* Zen 5: one padded eight-lane call is cheaper (measured); fall through */
    case 7:
    case 6:
#else
    case 7:
    case 6:
    case 5:
#endif
        {
            blst_p1_affine PK_pad[8];''')
    old = ('        case 7:\n        case 6:\n            hash_to_g2_8x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);\n'
           '            break;')
    assert result.count(old) == 2, ('hash', result.count(old))
    result = result.replace(old, '#if ' + guard + '''
        case 6:
            if (avxpos4_host_profile() != AVXPOS4_HOST_ZEN5) {
                hash_to_g2_4x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
                hash_to_g2_2x(H_jac + 4, msg8 + 4, msg_len8 + 4, DST, c->DST_len, aug8 + 4, aug_len8 + 4);
                break;
            }
            /* Zen 5: one padded eight-lane call is cheaper (measured); fall through */
        case 7:
#else
        case 7:
        case 6:
#endif
            hash_to_g2_8x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
            break;''')
    old = ('        case 5:\n            hash_to_g2_4x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);')
    assert result.count(old) == 2, ('hash5', result.count(old))
    result = result.replace(old, '''        case 5:
#if ''' + guard + '''
            if (avxpos4_host_profile() == AVXPOS4_HOST_ZEN5) {
                /* Zen 5: one padded eight-lane call is cheaper (measured). */
                hash_to_g2_8x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);
                break;
            }
#endif
            hash_to_g2_4x(H_jac, msg8, msg_len8, DST, c->DST_len, aug8, aug_len8);''')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, default=Path(__import__('os').path.expandvars("$ARTIFACT/src/aggregate_avx.c")))
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    raw = args.reference.read_bytes()
    digest = hashlib.sha256(raw).hexdigest()
    result = (f"/* Generated by scripts/gen_vms8_route.py; reference SHA256 {digest}.\n"
              " * Conditional one/two/four/eight-point frontends, complete G2 sums and the pairing adapter. */\n" + transform(raw.decode()))
    write("src/generated/vms8_aggregate.h", result, args.check)
    write("experiments/vms8-route-generated.json", json.dumps(dict(
        reference="src/aggregate_avx.c", reference_sha256=digest,
        replacements=["groupcheck_g1_affines_batch8", "groupcheck_g2_affines_batch8"],
        conditional_replacements=['singleton subgroup compatibility (case1)', 'singleton pmul compatibility (case1, both case5 sum configurations)', 'singleton RO hash (case1 and fifth item of case5)']+[f'scalar_mul_p{g}_affine_batch{w}_to_jacobian' for g in (1,2) for w in (2,4,8)]+[
            'groupcheck_g1_affines_batch4','groupcheck_g2_affines_batch4',
            'groupcheck_g1_affines_batch2','groupcheck_g2_affines_batch2',
            'compressed_sig_uncompress_select (two scalar decodes -> native2)',
            'hash_to_g2_2x (two messages; four useful SWU images)',
            'sig_scalar_accumulate_select (fused sum2 at ncase=2 and tail of 6)',
            'fixed2 frontend scheduling and synthesized singleton G1/G2 subgroup predicates',
            'p2_add_assign_dadd','p2_sum_jacobian_dadd','sig_scalar_accumulate_select (fused sum4)',
            'fixed4 frontend scheduling and synthesized singleton G1 subgroup predicate',
            'miller_loop_mav_scheduled_vec','pairing_run_miller_and_accumulate',
            'pairing_accumulate_gt','PAIRING_FinalVerify_vec',
            'hash_to_g2_msg32_select (optional RO batch affine conversion)',
            'final mixed RO hash (optional whole-chunk affine conversion)',
            'measured tail widths per host (G2 subgroup 5/6, G1 pmul 5, RO hash 5/6; production route only)'],
        generated_sha256=hashlib.sha256(result.encode()).hexdigest(),
        scope="Guarded one/two/four/eight-point stages, complete G2 sum and fixed2/fixed4 scheduling; generic pairing adapter uses R52 narrow/wide Miller and final exponentiation with the original grouping decisions; BLST R384 GT multiplication preserved. PREFRONTEND1 retains historical frontends; PREFRONTEND2 and PREFRONTEND4 retain historical frontends; earlier controls remain isolated."), indent=2)+"\n", args.check)
    print(f"{'Verified' if args.check else 'Generated'} VMS routes: one/two/four/eight-point stages, complete G2 sums and the pairing adapter")


if __name__ == "__main__":
    main()
