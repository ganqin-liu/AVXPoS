/* Isolated mixed, fixed-two and fixed-four VMS routes, with guarded historical controls.
 * A checked generator retains the actual dispatch and zero-bit wrappers,
 * adds native four-point stages/complete G2 sum, and shares the existing
 * pairing chunk and context boundaries. The original artifact is read-only.
 */
#include "avxpos4_vms8.h"
#include "avxpos4_pairing.h"
#include "avxpos4_frontend4.h"
#include "avxpos4_hash4.h"
#include "avxpos4_pmul4.h"
#include "avxpos4_frontend2.h"
#include "avxpos4_hash2.h"
#include "avxpos4_pmul2.h"
#include "optimization_config.h"
#include "avxpos4_hash1.h"
#include "frontend1_compat.h"
#include "frontend1_config.h"
#include "backend_config.h"
#include "native_frontend.h"
#include "avxpos4_sum8.h"
#include "host_profile.h"
#define blst_p2s_uncompress_batch8_v8x avxpos4_p2s_uncompress_batch8_v8x
#ifdef AVXPOS4_VMS8_DECODE_ONLY
#define pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec avxpos4_vms8_decode_only_accumulate
#define RENAME(name) avxpos4_decode_ref_##name
#define ROUTE_FINAL avxpos4_vms8_decode_only_finalverify
#elif defined(AVXPOS4_VMS8_PREHASH)
#define pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec avxpos4_vms8_prehash_accumulate
#define RENAME(name) avxpos4_prehash_ref_##name
#define ROUTE_FINAL avxpos4_vms8_prehash_finalverify
#elif defined(AVXPOS4_VMS8_PREPMUL)
#define hash_to_g2_8x avxpos4_hash_to_g2_8x
#define pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec avxpos4_vms8_prepmul_accumulate
#define RENAME(name) avxpos4_prepmul_ref_##name
#define ROUTE_FINAL avxpos4_vms8_prepmul_finalverify
#elif defined(AVXPOS4_VMS8_PREMILLER)
#define AVXPOS4_VMS8_NEW_PMUL 1
#define hash_to_g2_8x avxpos4_hash_to_g2_8x
#define pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec avxpos4_vms8_premiller_accumulate
#define RENAME(name) avxpos4_premiller_ref_##name
#define ROUTE_FINAL avxpos4_vms8_premiller_finalverify
#elif defined(AVXPOS4_VMS8_PREFRONTEND4)
#define AVXPOS4_VMS8_NEW_PMUL 1
#define AVXPOS4_VMS8_NEW_PAIRING 1
#define hash_to_g2_8x avxpos4_hash_to_g2_8x
#define pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec avxpos4_vms8_prefrontend4_accumulate
#define RENAME(name) avxpos4_prefrontend4_ref_##name
#define ROUTE_FINAL avxpos4_vms8_prefrontend4_finalverify
#define ROUTE_COMMIT avxpos4_vms8_prefrontend4_commit
#define ROUTE_GT avxpos4_vms8_prefrontend4_finalverify_with_gt
#elif defined(AVXPOS4_VMS8_PREFRONTEND2)
#define AVXPOS4_VMS8_NEW_PMUL 1
#define AVXPOS4_VMS8_NEW_PAIRING 1
#define AVXPOS4_VMS_NEW_FRONTEND4 1
#define hash_to_g2_8x avxpos4_hash_to_g2_8x
#define pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec avxpos4_vms8_prefrontend2_accumulate
#define RENAME(name) avxpos4_vms8_prefrontend2_ref_##name
#define ROUTE_FINAL avxpos4_vms8_prefrontend2_finalverify
#define ROUTE_COMMIT avxpos4_vms8_prefrontend2_commit
#define ROUTE_GT avxpos4_vms8_prefrontend2_finalverify_with_gt
#elif defined(AVXPOS4_VMS8_PREFRONTEND1)
#define AVXPOS4_VMS8_NEW_PMUL 1
#define AVXPOS4_VMS8_NEW_PAIRING 1
#define AVXPOS4_VMS_NEW_FRONTEND4 1
#define AVXPOS4_VMS_NEW_FRONTEND2 1
#define hash_to_g2_8x avxpos4_hash_to_g2_8x
#define pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec avxpos4_vms8_prefrontend1_accumulate
#define RENAME(name) avxpos4_vms8_prefrontend1_ref_##name
#define ROUTE_FINAL avxpos4_vms8_prefrontend1_finalverify
#define ROUTE_COMMIT avxpos4_vms8_prefrontend1_commit
#define ROUTE_GT avxpos4_vms8_prefrontend1_finalverify_with_gt
#elif defined(AVXPOS4_VMS2_ONLY)
#define AVXPOS4_VMS8_NEW_PMUL 1
#define AVXPOS4_VMS8_NEW_PAIRING 1
#define AVXPOS4_VMS_NEW_FRONTEND4 1
#define AVXPOS4_VMS_NEW_FRONTEND2 1
#define hash_to_g2_8x avxpos4_hash_to_g2_8x
#define pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec avxpos4_vms2_accumulate
#define RENAME(name) avxpos4_vms2_ref_##name
#define ROUTE_FINAL avxpos4_vms2_finalverify
#define ROUTE_COMMIT avxpos4_vms2_commit
#define ROUTE_GT avxpos4_vms2_finalverify_with_gt
#elif defined(AVXPOS4_VMS4_ONLY)
#define AVXPOS4_VMS8_NEW_PMUL 1
#define AVXPOS4_VMS8_NEW_PAIRING 1
#define AVXPOS4_VMS_NEW_FRONTEND4 1
#define hash_to_g2_8x avxpos4_hash_to_g2_8x
#define pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec avxpos4_vms4_accumulate
#define RENAME(name) avxpos4_vms4_ref_##name
#define ROUTE_FINAL avxpos4_vms4_finalverify
#define ROUTE_COMMIT avxpos4_vms4_commit
#define ROUTE_GT avxpos4_vms4_finalverify_with_gt
#else
#define AVXPOS4_VMS_BACKEND_FINAL 1
/* Individual historical stage/sum controls retain their boundary route.
 * The fused helper implements the selected native frontend as a whole. */
#if AVXPOS4_OPT_STAGE_FUSION && AVXPOS4_OPT_PMUL_SUM2 && AVXPOS4_OPT_PMUL_SUM4 && AVXPOS4_FRONTEND1_SUBGROUP_G1 && AVXPOS4_FRONTEND1_SUBGROUP_G2 && AVXPOS4_FRONTEND1_PMUL_G1 && AVXPOS4_FRONTEND1_PMUL_G2
#define AVXPOS4_VMS_NATIVE_FRONTEND 1
#endif
#define AVXPOS4_VMS_NEW_FRONTEND1 1
#define AVXPOS4_VMS8_NEW_PMUL 1
#define AVXPOS4_VMS8_NEW_PAIRING 1
#define AVXPOS4_VMS_NEW_FRONTEND4 1
#define AVXPOS4_VMS_NEW_FRONTEND2 1
#define hash_to_g2_8x avxpos4_hash_to_g2_8x
#define pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec avxpos4_vms8_accumulate
#define RENAME(name) avxpos4_ref_##name
#define ROUTE_FINAL avxpos4_vms8_finalverify
#define ROUTE_COMMIT avxpos4_vms8_commit
#define ROUTE_GT avxpos4_vms8_finalverify_with_gt
#endif

#ifdef AVXPOS4_VMS_NEW_FRONTEND4
#define blst_p2s_uncompress_batch4_v4x avxpos4_p2s_uncompress_batch4_v4x
#define hash_to_g2_4x avxpos4_hash_to_g2_4x
#endif

#ifdef AVXPOS4_VMS_NEW_FRONTEND2
#define hash_to_g2_2x avxpos4_hash_to_g2_2x
#endif

/* Namespace every other externally defined function in aggregate_avx.c so
 * the original and experimental routes can coexist in one executable. */
#define p2_affines_groupcheck_batch8_vec RENAME(p2_affines_groupcheck_batch8_vec)
#define p1_affines_groupcheck_batch8_vec RENAME(p1_affines_groupcheck_batch8_vec)
#define miller_loop_mav_scheduled_vec RENAME(miller_loop_mav_scheduled_vec)
#define pairing_chk_n_aggr_pk_in_g2_vec RENAME(pairing_chk_n_aggr_pk_in_g2_vec)
#define pairing_chk_n_mul_n_aggr_pk_in_g2_vec RENAME(pairing_chk_n_mul_n_aggr_pk_in_g2_vec)
#define pairing_chk_n_aggr_pk_in_g1_vec RENAME(pairing_chk_n_aggr_pk_in_g1_vec)
#define pairing_chk_n_mul_n_aggr_pk_in_g1_vec RENAME(pairing_chk_n_mul_n_aggr_pk_in_g1_vec)
#define pairing_chk_n_aggr_pk_in_g2_batch8_vec RENAME(pairing_chk_n_aggr_pk_in_g2_batch8_vec)
#define pairing_chk_n_mul_n_aggr_pk_in_g2_batch8_vec RENAME(pairing_chk_n_mul_n_aggr_pk_in_g2_batch8_vec)
#define pairing_chk_n_aggr_pk_in_g1_batch8_vec RENAME(pairing_chk_n_aggr_pk_in_g1_batch8_vec)
#define pairing_chk_n_mul_n_aggr_pk_in_g1_batch8_vec RENAME(pairing_chk_n_mul_n_aggr_pk_in_g1_batch8_vec)
#define pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_vec RENAME(pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_vec)
#define pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec RENAME(pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec)
#define pairing_chk_n_mul_n_aggr_pk_in_g1_mloop_n_msg32_scalar64_vec RENAME(pairing_chk_n_mul_n_aggr_pk_in_g1_mloop_n_msg32_scalar64_vec)
#define pairing_finalverify_vec RENAME(pairing_finalverify_vec)
#define core_verify_pk_in_g1_vec RENAME(core_verify_pk_in_g1_vec)
#define core_verify_pk_in_g1_v2 RENAME(core_verify_pk_in_g1_v2)

#ifdef AVXPOS4_VMS8_DECODE_ONLY
#include "aggregate_avx.c"
#else
#include "generated/vms8_aggregate.h"
#endif

int ROUTE_FINAL(const blst_pairing *ctx)
{ return ctx ? pairing_finalverify_vec(ctx,NULL) : 0; }

#ifdef AVXPOS4_VMS8_NEW_PAIRING
void ROUTE_COMMIT(blst_pairing *ctx)
{ if (ctx) PAIRING_Commit((PAIRING *)ctx); }
int ROUTE_GT(const blst_pairing *ctx,const blst_fp12 *gt)
{ return ctx ? pairing_finalverify_vec(ctx,(const vec384fp6 *)gt) : 0; }
#endif

#ifdef AVXPOS4_VMS8_PREPMUL
/* Exact original static wrappers, exported only in the benchmark control. */
void avxpos4_p1_affine_pmul8_reference(blst_p1 out[8],const blst_p1_affine in[8],
    const uint8_t *const scalars[8],size_t nbits)
{ scalar_mul_p1_affine_batch8_to_jacobian(out,in,scalars,nbits); }
void avxpos4_p2_affine_pmul8_reference(blst_p2 out[8],const blst_p2_affine in[8],
    const uint8_t *const scalars[8],size_t nbits)
{ scalar_mul_p2_affine_batch8_to_jacobian(out,in,scalars,nbits); }
void avxpos4_p1_affine_pmul4_reference(blst_p1 out[4],const blst_p1_affine in[4],
    const uint8_t *const scalars[4],size_t nbits)
{ scalar_mul_p1_affine_batch4_to_jacobian(out,in,scalars,nbits); }
void avxpos4_p2_affine_pmul4_reference(blst_p2 out[4],const blst_p2_affine in[4],
    const uint8_t *const scalars[4],size_t nbits)
{ scalar_mul_p2_affine_batch4_to_jacobian(out,in,scalars,nbits); }
void avxpos4_p2_sum4_reference(blst_p2 *out,const blst_p2 in[4])
{ p2_sum_jacobian_dadd((POINTonE23 *)out,(const POINTonE23 *)in,4); }
void avxpos4_p2_add_reference(blst_p2 *out,const blst_p2 *in)
{ p2_add_assign_dadd((POINTonE23 *)out,(const POINTonE23 *)in); }
#endif

#ifdef AVXPOS4_VMS8_PREFRONTEND2
/* Actual inherited two-point wrappers, before this increment. */
void avxpos4_p1_affine_pmul2_reference(blst_p1 out[2],const blst_p1_affine in[2],
    const uint8_t *const scalars[2],size_t nbits)
{ scalar_mul_p1_affine_batch2_to_jacobian(out,in,scalars,nbits); }
void avxpos4_p2_affine_pmul2_reference(blst_p2 out[2],const blst_p2_affine in[2],
    const uint8_t *const scalars[2],size_t nbits)
{ scalar_mul_p2_affine_batch2_to_jacobian(out,in,scalars,nbits); }
#endif

#ifdef AVXPOS4_VMS8_PREFRONTEND1
/* Actual original singleton wrappers; compiled only into the preserved
 * immediate-prior control. Legacy NULL/zero-bit semantics stay observable. */
uint64_t avxpos4_p1_affine_groupcheck1_reference(const blst_p1_affine *in)
{ blst_p1 p;blst_p1_from_affine_local(&p,in);return groupcheck_g1_vec(&p); }
uint64_t avxpos4_p2_affine_groupcheck1_reference(const blst_p2_affine *in)
{ blst_p2 p;blst_p2_from_affine_local(&p,in);return groupcheck_g2_vec(&p); }
void avxpos4_p1_affine_pmul1_reference(blst_p1 *out,const blst_p1_affine *in,const uint8_t *scalar,size_t bits)
{ blst_p1_from_affine_local(out,in);scalar_mul_p1_single((POINTonE13 *)out,(const POINTonE13 *)out,scalar,bits); }
void avxpos4_p2_affine_pmul1_reference(blst_p2 *out,const blst_p2_affine *in,const uint8_t *scalar,size_t bits)
{ blst_p2_from_affine_local(out,in);scalar_mul_p2_single((POINTonE23 *)out,(const POINTonE23 *)out,scalar,bits); }
#endif

#ifdef AVXPOS4_VMS_BACKEND_FINAL
/* AggregateVerify range on the default route: the submitted bridge.c
 * avx_pairing_chk_n_aggr_pk_in_g1_range_ctx dispatch (8n -> mloop 8xn;
 * otherwise batch8 chunks, then mloop 4 / 2, then singletons), calling this
 * route's kernels, whose hashes, subgroup checks and Miller blocks are R52. */
int avxpos4_vms8_aggregate_range(blst_pairing *ctx,const blst_p1_affine *pk,
    const blst_p2_affine *sig,const uint8_t *msgs32,size_t n)
{
    static const size_t len8[8]={32,32,32,32,32,32,32,32};
    const void *msg8[8];
    size_t i=0;
    if (!ctx||!pk||!msgs32||!n) return 0;
    if (!(n&7))
        return pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec(ctx,pk,0,sig,0,msgs32,n)==BLST_SUCCESS;
    for (; i+8<=n; i+=8,sig=NULL) {
        for (size_t j=0;j<8;j++) msg8[j]=msgs32+(i+j)*32;
        if (pairing_chk_n_aggr_pk_in_g1_batch8_vec(ctx,pk+i,0,sig,0,msg8,len8,NULL,NULL)!=BLST_SUCCESS)
            return 0;
    }
    for (size_t w=4; w>=2; w/=2)
        if (i+w<=n) {
            if (pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec(ctx,pk+i,0,sig,0,msgs32+i*32,w)!=BLST_SUCCESS)
                return 0;
            i+=w;sig=NULL;
        }
    for (; i<n; i++,sig=NULL)
        if (pairing_chk_n_aggr_pk_in_g1_vec(ctx,pk+i,0,sig,0,msgs32+i*32,32,NULL,0)!=BLST_SUCCESS)
            return 0;
    return 1;
}
#endif
