#include "../src/optimization_config.h"
#include "../src/host_profile.h"
#include "avxpos4_vms8.h"
#include "avxpos4_pairing.h"
#include "fp12_avx.h"
#include "vms8_fixtures.h"
#include "point8_oracle.h"
#include "avxpos4_jacobian8.h"
#include <stdio.h>

#define REQUIRE(condition) do { if (!(condition)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#condition);exit(1); } } while (0)
static unsigned calls,lanes,checks,g1_calls,g2_calls,hash_calls,pmul1_calls,pmul2_calls;
static unsigned inside_affine_pmul,inside_affine_decode,inside_affine_subgroup;
static size_t miller_calls,miller_pairs,final_calls,fused_calls;

int __real_avxpos4_miller_loop_n(blst_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
int __wrap_avxpos4_miller_loop_n(blst_fp12 *out,const blst_p2_affine *q,const blst_p1_affine *p,size_t n)
{ ++miller_calls;miller_pairs+=n;return __real_avxpos4_miller_loop_n(out,q,p,n); }
int __real_avxpos4_miller_loop_1(blst_fp12 *,const blst_p2_affine *,const blst_p1_affine *);
int __wrap_avxpos4_miller_loop_1(blst_fp12 *out,const blst_p2_affine *q,const blst_p1_affine *p)
{ ++fused_calls;return __real_avxpos4_miller_loop_1(out,q,p); }
int __real_avxpos4_fp12_finalverify(const blst_fp12 *,const blst_fp12 *);
int __wrap_avxpos4_fp12_finalverify(const blst_fp12 *a,const blst_fp12 *b)
{ ++final_calls;return __real_avxpos4_fp12_finalverify(a,b); }

/* Link wrapping verifies that the new fused route actually reaches the new
 * decoder; it does not replace any arithmetic or change its result. */
uint64_t __real_avxpos4_p2s_uncompress_batch8_v8x(blst_p2_affine *,const uint8_t *,size_t);
uint64_t __wrap_avxpos4_p2s_uncompress_batch8_v8x(blst_p2_affine *out,const uint8_t *in,size_t n)
{
    ++calls;lanes+=(unsigned)n;++inside_affine_decode;
    uint64_t r=__real_avxpos4_p2s_uncompress_batch8_v8x(out,in,n);--inside_affine_decode;return r;
}
uint64_t __real_avxpos4_p1_affines_groupcheck_batch8(const blst_p1_affine *,size_t);
uint64_t __real_avxpos4_p2_affines_groupcheck_batch8(const blst_p2_affine *,size_t);
uint64_t __wrap_avxpos4_p1_affines_groupcheck_batch8(const blst_p1_affine *in,size_t n)
{
    REQUIRE(n==8);++g1_calls;++inside_affine_subgroup;
    uint64_t r=__real_avxpos4_p1_affines_groupcheck_batch8(in,n);--inside_affine_subgroup;return r;
}
uint64_t __wrap_avxpos4_p2_affines_groupcheck_batch8(const blst_p2_affine *in,size_t n)
{
    REQUIRE(n==8);++g2_calls;++inside_affine_subgroup;
    uint64_t r=__real_avxpos4_p2_affines_groupcheck_batch8(in,n);--inside_affine_subgroup;return r;
}

void __real_avxpos4_hash_to_g2_8x(blst_p2 [8],const unsigned char *const [8],const size_t [8],
    const unsigned char *,size_t,const unsigned char *const [8],const size_t [8]);
void __wrap_avxpos4_hash_to_g2_8x(blst_p2 out[8],const unsigned char *const msg[8],const size_t len[8],
    const unsigned char *dst,size_t dst_len,const unsigned char *const aug[8],const size_t aug_len[8])
{
    ++hash_calls;for (unsigned lane=0;lane<8;++lane) REQUIRE(len[lane]==32);
    __real_avxpos4_hash_to_g2_8x(out,msg,len,dst,dst_len,aug,aug_len);
}

int __real_avxpos4_p1_affine_pmul8(blst_p1 [8],const blst_p1_affine [8],const uint8_t *const [8],size_t);
int __real_avxpos4_p2_affine_pmul8(blst_p2 [8],const blst_p2_affine [8],const uint8_t *const [8],size_t);
int __wrap_avxpos4_p1_affine_pmul8(blst_p1 out[8],const blst_p1_affine in[8],const uint8_t *const s[8],size_t bits)
{ REQUIRE(bits==64);++pmul1_calls;++inside_affine_pmul;int r=__real_avxpos4_p1_affine_pmul8(out,in,s,bits);--inside_affine_pmul;return r; }
int __wrap_avxpos4_p2_affine_pmul8(blst_p2 out[8],const blst_p2_affine in[8],const uint8_t *const s[8],size_t bits)
{ REQUIRE(bits==64);++pmul2_calls;++inside_affine_pmul;int r=__real_avxpos4_p2_affine_pmul8(out,in,s,bits);--inside_affine_pmul;return r; }

/* Native calls and affine adapters count the same actual eight-way work. */
uint64_t __real_avxpos4_r52_g2_uncompress8(avxpos4_g2_jac8 *,uint8_t *,const uint8_t *,size_t);
uint64_t __wrap_avxpos4_r52_g2_uncompress8(avxpos4_g2_jac8 *o,uint8_t *f,const uint8_t *s,size_t n)
{ if (!inside_affine_decode) { ++calls;lanes+=(unsigned)n; } return __real_avxpos4_r52_g2_uncompress8(o,f,s,n); }
uint8_t __real_avxpos4_r52_g1_jac8_subgroup(const avxpos4_g1_jac8 *);
uint8_t __wrap_avxpos4_r52_g1_jac8_subgroup(const avxpos4_g1_jac8 *p)
{ if (!inside_affine_subgroup) ++g1_calls;return __real_avxpos4_r52_g1_jac8_subgroup(p); }
int __real_avxpos4_r52_g1_pmul8(avxpos4_g1_jac8 *,const avxpos4_g1_jac8 *,const uint8_t *const [8],size_t);
int __wrap_avxpos4_r52_g1_pmul8(avxpos4_g1_jac8 *o,const avxpos4_g1_jac8 *p,const uint8_t *const s[8],size_t b)
{ if (!inside_affine_pmul) ++pmul1_calls;return __real_avxpos4_r52_g1_pmul8(o,p,s,b); }
uint8_t __real_avxpos4_r52_g2_jac8_subgroup(const avxpos4_g2_jac8 *);
uint8_t __wrap_avxpos4_r52_g2_jac8_subgroup(const avxpos4_g2_jac8 *p)
{ if (!inside_affine_subgroup) ++g2_calls;return __real_avxpos4_r52_g2_jac8_subgroup(p); }
int __real_avxpos4_r52_g2_pmul8(avxpos4_g2_jac8 *,const avxpos4_g2_jac8 *,const uint8_t *const [8],size_t);
int __wrap_avxpos4_r52_g2_pmul8(avxpos4_g2_jac8 *o,const avxpos4_g2_jac8 *p,const uint8_t *const s[8],size_t b)
{ if (!inside_affine_pmul) ++pmul2_calls;return __real_avxpos4_r52_g2_pmul8(o,p,s,b); }
static void compare_flags(const vms8_fixtures *f,size_t n,unsigned pk_check,unsigned sig_check,int expect_valid,BLST_ERROR expect_error)
{
    blst_pairing *old=vms8_context(),*now=vms8_context();
    BLST_ERROR a=pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(
        old,f->pk,pk_check,&f->sig[0][0],sig_check,&f->msg[0][0],&f->scalar[0][0],n);
    calls=lanes=g1_calls=g2_calls=hash_calls=pmul1_calls=pmul2_calls=0;
    miller_calls=miller_pairs=final_calls=fused_calls=0;
    BLST_ERROR b=avxpos4_vms8_accumulate(now,f->pk,pk_check,&f->sig[0][0],sig_check,&f->msg[0][0],&f->scalar[0][0],n);
    REQUIRE(a==b && b==expect_error);
    if (b==BLST_SUCCESS) {
        unsigned tail=(unsigned)(n%8),expected_calls=(unsigned)(n/8)+(tail>=5);
        unsigned expected_lanes=(unsigned)(n/8)*8+(tail>=5?tail:0);
        REQUIRE(calls==expected_calls && lanes==expected_lanes);
        REQUIRE(g1_calls==(pk_check?expected_calls:0));
#if AVXPOS4_OPT_MEASURED_TAILS
        /* Measured tail widths (paper revision): G2 subgroup 5/6 and RO hash 6 no longer pad to eight; G1 pmul 5
         * runs 4+1. */
        /* Zen 5 pads G1 scalar multiplication at 5 and RO hashing at 5 and 6 to eight lanes. */
        const unsigned zen5=avxpos4_host_profile()==AVXPOS4_HOST_ZEN5;
        REQUIRE(g2_calls==(sig_check?(unsigned)(n/8)+(tail>=7):0));
        REQUIRE(hash_calls==(unsigned)(n/8)+(zen5?(tail>=5):(tail>=7)));
        REQUIRE(pmul1_calls==(unsigned)(n/8)+(zen5?(tail>=5):(tail>=6)));
#else
        REQUIRE(g2_calls==(sig_check?expected_calls:0));
        REQUIRE(hash_calls==(unsigned)(n/8)+(tail>=6));
        REQUIRE(pmul1_calls==(unsigned)(n/8)+(tail>=5));
#endif
        REQUIRE(pmul2_calls==(unsigned)(n/8)+(tail>=7));
        REQUIRE(miller_calls==(n+63)/64 && miller_pairs==n && final_calls==0 && fused_calls==0);
        blst_pairing_commit(old);blst_pairing_commit(now);
        int av=pairing_finalverify_vec(old,NULL),bv=avxpos4_vms8_finalverify(now);
        /* FinalVerify's signature term: one fused n=1 loop (R48 miller_loop_vec). */
        REQUIRE(miller_calls==(n+63)/64 && miller_pairs==n && final_calls==1 && fused_calls==1);
        if (av!=bv || !!bv!=expect_valid)
            fprintf(stderr,"VMS mismatch n=%zu pk=%u sig=%u old=%d new=%d expected=%d\n",n,pk_check,sig_check,av,bv,expect_valid);
        REQUIRE(av==bv && !!bv==expect_valid);
    }
    free(old);free(now);++checks;
}
/* AggregateVerify range (R52 route) against BLST pairing on the same inputs:
 * aggregate signature of the first n signatures, optional corrupted message
 * or swapped keys; the signature enters with the range (as in single-ctx
 * Go calls) or not at all (worker contexts: expect failure without it). */
static unsigned av_checks;
static void av_compare(const vms8_fixtures *f,size_t n,unsigned variant)
{
    uint8_t msg[VMS8_FIXTURE_COUNT][32];blst_p1_affine pk[VMS8_FIXTURE_COUNT];
    memcpy(msg,f->msg,sizeof(msg));memcpy(pk,f->pk,sizeof(pk));
    if (variant==1) msg[n/2][5]^=1;
    if (variant==2&&n>1) { blst_p1_affine t=pk[0];pk[0]=pk[n-1];pk[n-1]=t; }
    blst_p2 acc;memset(&acc,0,sizeof(acc));
    for (size_t i=0;i<n;++i) {
        blst_p2_affine s;REQUIRE(blst_p2_uncompress(&s,f->sig[i])==BLST_SUCCESS);
        blst_p2_add_or_double_affine(&acc,&acc,&s);
    }
    blst_p2_affine agg;blst_p2_to_affine(&agg,&acc);
    blst_pairing *ref=vms8_context();
    for (size_t i=0;i<n;++i)
        REQUIRE(blst_pairing_aggregate_pk_in_g1(ref,&pk[i],i?NULL:&agg,msg[i],32,NULL,0)==BLST_SUCCESS);
    blst_pairing_commit(ref);
    int want=blst_pairing_finalverify(ref,NULL);free(ref);
    REQUIRE(want==(variant==0||(variant==2&&n==1)));
    for (unsigned with_sig=0;with_sig<2;++with_sig) {
        blst_pairing *ctx=vms8_context();
        REQUIRE(avxpos4_vms8_aggregate_range(ctx,pk,with_sig?&agg:NULL,&msg[0][0],n)==1);
        avxpos4_vms8_commit(ctx);
        REQUIRE(avxpos4_vms8_finalverify(ctx)==(with_sig?want:0));
        free(ctx);++av_checks;
    }
}

static void compare(const vms8_fixtures *f,size_t n,unsigned pk_check,int expect_valid,BLST_ERROR expect_error)
{ compare_flags(f,n,pk_check,1,expect_valid,expect_error); }

int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    vms8_fixtures good,work;vms8_make_fixtures(&good);
    for (unsigned i=0;i<VMS8_FIXTURE_COUNT;++i) {
        blst_p2_affine sig;REQUIRE(blst_p2_uncompress(&sig,good.sig[i])==BLST_SUCCESS);
        REQUIRE(blst_core_verify_pk_in_g1(&good.pk[i],&sig,1,good.msg[i],32,vms8_dst,sizeof(vms8_dst)-1,NULL,0)==BLST_SUCCESS);
    }
    for (size_t n=1;n<=17;++n) for (unsigned pk_check=0;pk_check<2;++pk_check) compare(&good,n,pk_check,1,BLST_SUCCESS);
    const size_t sizes[]={24,32,63,64,65};
    for (unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);++i) for (unsigned pk_check=0;pk_check<2;++pk_check) compare(&good,sizes[i],pk_check,1,BLST_SUCCESS);
    compare_flags(&good,8,1,0,1,BLST_SUCCESS);compare_flags(&good,13,0,0,1,BLST_SUCCESS);
    for (unsigned pattern=0;pattern<4;++pattern) {
        work=good;
        for (unsigned lane=0;lane<VMS8_FIXTURE_COUNT;++lane) {
            memset(work.scalar[lane],pattern==0?0:pattern==1?255:pattern==2?0xaa:0,8);
            if (pattern==3) work.scalar[lane][0]=(uint8_t)(lane%17);
        }
        for (unsigned n=5;n<=9;++n) compare(&work,n,1,1,BLST_SUCCESS);
    }
    for (unsigned lane=0;lane<8;++lane) {
        work=good;work.sig[lane][0]&=0x7f;compare(&work,8,0,0,BLST_BAD_ENCODING);
    }
    work=good;work.sig[12][0]&=0x7f;compare(&work,13,0,0,BLST_BAD_ENCODING);
    work=good;work.msg[3][17]^=1;compare(&work,8,0,0,BLST_SUCCESS);
    work=good;work.pk[2]=work.pk[3];compare(&work,8,0,0,BLST_SUCCESS);
    work=good;memcpy(work.sig[4],work.sig[5],96);compare(&work,8,0,0,BLST_SUCCESS);
    work=good;
    p8_oracle outsider;p8_seed(&outsider,2,8237,1);
    REQUIRE(!blst_p2_in_g2(&outsider.p2));blst_p2_compress(work.sig[6],&outsider.p2);
    compare(&work,8,0,0,BLST_POINT_NOT_IN_GROUP);
    p8_oracle outsider_pk;p8_seed(&outsider_pk,1,38119,1);REQUIRE(!blst_p1_in_g1(&outsider_pk.p1));
    blst_p1_affine bad_pk;blst_p1_to_affine(&bad_pk,&outsider_pk.p1);
    for (unsigned lane=0;lane<8;++lane) {
        work=good;work.pk[lane]=bad_pk;compare(&work,8,1,0,BLST_POINT_NOT_IN_GROUP);
        work=good;memset(&work.pk[lane],0,sizeof(work.pk[lane]));compare(&work,8,1,0,BLST_POINT_NOT_IN_GROUP);
        work=good;memset(work.sig[lane],0,96);work.sig[lane][0]=0xc0;compare(&work,8,1,0,BLST_POINT_NOT_IN_GROUP);
        work=good;blst_p2_compress(work.sig[lane],&outsider.p2);compare(&work,8,1,0,BLST_POINT_NOT_IN_GROUP);
    }
    for (unsigned n=5;n<=7;++n) {
        work=good;work.pk[n-1]=bad_pk;compare(&work,n,1,0,BLST_POINT_NOT_IN_GROUP);
        work=good;blst_p2_compress(work.sig[n-1],&outsider.p2);compare(&work,n,1,0,BLST_POINT_NOT_IN_GROUP);
    }
    for (size_t n=1;n<=VMS8_FIXTURE_COUNT;n+=(n<17?1:n<24?7:n<63?8:1))
        for (unsigned variant=0;variant<3;++variant) av_compare(&good,n,variant);
    {
        blst_pairing *c=vms8_context();
        REQUIRE(avxpos4_vms8_aggregate_range(c,good.pk,NULL,&good.msg[0][0],0)==0);
        REQUIRE(avxpos4_vms8_aggregate_range(NULL,good.pk,NULL,&good.msg[0][0],8)==0);
        REQUIRE(avxpos4_vms8_aggregate_range(c,NULL,NULL,&good.msg[0][0],8)==0);
        free(c);
    }
    blst_pairing *ctx=vms8_context();
    REQUIRE(avxpos4_vms8_accumulate(ctx,good.pk,0,&good.sig[0][0],1,&good.msg[0][0],&good.scalar[0][0],0)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_vms8_accumulate(NULL,good.pk,0,&good.sig[0][0],1,&good.msg[0][0],&good.scalar[0][0],8)==BLST_BAD_ENCODING);
    free(ctx);
    printf("PASS VMS8 integration: %u old/new fused-route comparisons; 65 scalar BLST hash signatures; n=1..17/24/32/63/64/65, actual decoder/subgroup/hash/pmul plus R52 Miller (chunks <=64, signature n=1) and finalverify routing, scalar edge patterns, independent check flags, malformed/non-subgroup/infinity/wrong-signature cases; %u AggregateVerify range/BLST comparisons (8n/8/4/2/1 dispatch, wrong message, swapped keys, no signature)\n",checks,av_checks);
    return 0;
}
