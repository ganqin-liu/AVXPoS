#include "avxpos4_vms8.h"
#include "avxpos4_pairing.h"
#include "fp12_avx.h"
#include "vms8_fixtures.h"
#include <stdio.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);exit(1); } } while (0)
static unsigned checks;
static void same_verify(blst_pairing *ctx,const blst_fp12 *external,int expected)
{
    int a=avxpos4_vms8_finalverify_with_gt(ctx,external);
    int b=pairing_finalverify_vec(ctx,(const vec384fp6 *)external);
    int c=blst_pairing_finalverify(ctx,external);
    REQUIRE(!!a==expected&&!!b==expected&&!!c==expected);++checks;
}
static void min_pk_context(const vms8_fixtures *f)
{
    blst_pairing *ctx=vms8_context();blst_p2_affine sig;
    REQUIRE(blst_p2_uncompress(&sig,f->sig[0])==BLST_SUCCESS);
    blst_fp12 gtsig;blst_aggregated_in_g2(&gtsig,&sig);
    same_verify(ctx,NULL,0);same_verify(ctx,&gtsig,0);
    REQUIRE(blst_pairing_aggregate_pk_in_g1(ctx,f->pk,&sig,f->msg[0],32,NULL,0)==BLST_SUCCESS);
    same_verify(ctx,NULL,0); /* Finalverify must not commit pending terms. */
    avxpos4_vms8_commit(ctx);same_verify(ctx,NULL,1);same_verify(ctx,&gtsig,1);
    uint32_t ctrl;memcpy(&ctrl,ctx,sizeof(ctrl));
    uint32_t invalid=(ctrl&~UINT32_C(3))|3;memcpy(ctx,&invalid,sizeof(invalid));
    same_verify(ctx,NULL,0);same_verify(ctx,&gtsig,1); /* External GT has priority. */
    memcpy(ctx,&ctrl,sizeof(ctrl));
    blst_pairing_init(ctx,1,vms8_dst,sizeof(vms8_dst)-1);
    REQUIRE(blst_pairing_aggregate_pk_in_g1(ctx,f->pk,NULL,f->msg[0],32,NULL,0)==BLST_SUCCESS);
    avxpos4_vms8_commit(ctx);same_verify(ctx,NULL,0);same_verify(ctx,&gtsig,1);
    blst_fp12 wrong=gtsig;blst_fp12_sqr(&wrong,&wrong);same_verify(ctx,&wrong,0);
    free(ctx);
}
static void min_sig_context(void)
{
    const uint8_t dst[]="BLS_SIG_BLS12381G1_XMD:SHA-256_SSWU_RO_POP_";
    uint8_t ikm[32]={0x48},msg[7]={1,2,3,4,5,6,7};
    blst_scalar sk;blst_p1 hash,signature;blst_p2 key;blst_p1_affine sig;blst_p2_affine pk;
    blst_keygen(&sk,ikm,32,NULL,0);blst_sk_to_pk_in_g2(&key,&sk);blst_p2_to_affine(&pk,&key);
    blst_hash_to_g1(&hash,msg,sizeof(msg),dst,sizeof(dst)-1,NULL,0);
    blst_sign_pk_in_g2(&signature,&hash,&sk);blst_p1_to_affine(&sig,&signature);
    blst_pairing *ctx=vms8_context();blst_pairing_init(ctx,1,dst,sizeof(dst)-1);
    REQUIRE(blst_pairing_aggregate_pk_in_g2(ctx,&pk,&sig,msg,sizeof(msg),NULL,0)==BLST_SUCCESS);
    same_verify(ctx,NULL,0);avxpos4_vms8_commit(ctx);same_verify(ctx,NULL,1);
    blst_fp12 gt;blst_aggregated_in_g1(&gt,&sig);same_verify(ctx,&gt,1);
    blst_fp12_sqr(&gt,&gt);same_verify(ctx,&gt,0);free(ctx);
}
static void fused(blst_pairing *ctx,const vms8_fixtures *f,size_t start,size_t n,int old)
{
    BLST_ERROR error;
    if (old) error=pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(
        ctx,f->pk+start,1,f->sig[start],1,f->msg[start],f->scalar[start],n);
    else error=avxpos4_vms8_accumulate(ctx,f->pk+start,1,f->sig[start],1,f->msg[start],f->scalar[start],n);
    REQUIRE(error==BLST_SUCCESS);
}
static void accumulation_and_merge(const vms8_fixtures *f)
{
    for (unsigned old=0;old<2;++old) {
        blst_pairing *a=vms8_context(),*b=vms8_context();
        fused(a,f,0,7,0);fused(a,f,7,9,0);same_verify(a,NULL,1);
        fused(b,f,16,17,old);blst_pairing_commit(a);blst_pairing_commit(b);
        REQUIRE(blst_pairing_merge(a,b)==BLST_SUCCESS);same_verify(a,NULL,1);
        free(a);free(b);
    }
    // A public BLST aggregate buffers one term before the new fused route
    // receives its batch. That route must flush the pending term with the R48 adapter.
    blst_pairing *a=vms8_context();blst_p2_affine sig;
    REQUIRE(blst_p2_uncompress(&sig,f->sig[0])==BLST_SUCCESS);
    REQUIRE(blst_pairing_aggregate_pk_in_g1(a,f->pk,&sig,f->msg[0],32,NULL,0)==BLST_SUCCESS);
    fused(a,f,1,8,0);same_verify(a,NULL,1);free(a);
}
int main(void)
{
    __builtin_cpu_init();if (!__builtin_cpu_supports("avx512ifma")) return 77;
    vms8_fixtures f;vms8_make_fixtures(&f);
    min_pk_context(&f);min_sig_context();accumulation_and_merge(&f);
    REQUIRE(!avxpos4_vms8_finalverify(NULL));REQUIRE(!avxpos4_vms8_finalverify_with_gt(NULL,NULL));
    printf("PASS Pairing contexts: %u adapter/R48/BLST comparisons; empty/pending/committed flags, both signature groups, external GT priority, no-signature and invalid-group branches, successive accumulates, old/new merges and buffered-tail flush\n",checks);
    return 0;
}
