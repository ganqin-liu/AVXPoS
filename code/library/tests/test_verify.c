#define _GNU_SOURCE
#include "avxpos4_verify.h"
#include "avxpos4_pairing.h"
#include "../src/pairing_r52_internal.h"
#include "verify_fixtures.h"
#include "point8_oracle.h"
#include <sys/mman.h>
#include <unistd.h>

static unsigned assertions,add_calls,product_calls,old_aggregate_discrepancies;
/* Branch taken inside the R48 Single/FAV pairing check. */
static unsigned unmerged_calls,fused_calls,narrow_calls;
static verify_fixtures fixtures;
#define REQUIRE(x) do { ++assertions; if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
extern int avx_p1s_add_affine(const blst_p1_affine *,size_t,blst_p1_affine *);
extern BLST_ERROR core_verify_pk_in_g1_v2(const blst_p1_affine *,const blst_p2_affine *,int,
    const void *,size_t,const void *,size_t,const void *,size_t);
extern int __real_avxpos4_g1_8_add(avxpos4_g1_8 *,const avxpos4_g1_8 *,const avxpos4_g1_8 *,unsigned);
int __wrap_avxpos4_g1_8_add(avxpos4_g1_8 *r,const avxpos4_g1_8 *a,const avxpos4_g1_8 *b,unsigned radix)
{ REQUIRE(radix==52);++add_calls;return __real_avxpos4_g1_8_add(r,a,b,radix); }
/* Single/FAV use the R48 core_verify_pk_in_g1_v2 two-term pairing check:
 * finite signature -> two-way unmerged lanes; infinite signature -> fused
 * n=1 loop; the narrow loop is not used. */
extern int __real_avxpos4_single_pairing_is_one(const blst_p2_affine *,const blst_p1_affine *);
int __wrap_avxpos4_single_pairing_is_one(const blst_p2_affine *q,const blst_p1_affine *p)
{ ++product_calls;return __real_avxpos4_single_pairing_is_one(q,p); }
extern int __real_r52_miller_2_unmerged(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *);
int __wrap_r52_miller_2_unmerged(r52_fp12 *o,const blst_p2_affine *q,const blst_p1_affine *p)
{ ++unmerged_calls;return __real_r52_miller_2_unmerged(o,q,p); }
extern int __real_r52_miller_1_fused(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *);
int __wrap_r52_miller_1_fused(r52_fp12 *o,const blst_p2_affine *q,const blst_p1_affine *p)
{ ++fused_calls;return __real_r52_miller_1_fused(o,q,p); }
extern int __real_r52_miller_narrow(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
int __wrap_r52_miller_narrow(r52_fp12 *o,const blst_p2_affine *q,const blst_p1_affine *p,size_t n)
{ ++narrow_calls;return __real_r52_miller_narrow(o,q,p,n); }
static void reset_routes(void) { product_calls=unmerged_calls=fused_calls=narrow_calls=0; }
/* Exact R48 route for one Single/FAV call. */
static void require_route(const blst_p2_affine *sig,int reached)
{
    if (!reached) { REQUIRE(product_calls==0&&unmerged_calls==0&&fused_calls==0&&narrow_calls==0);return; }
    int inf=blst_p2_affine_is_inf(sig);
    REQUIRE(product_calls==1&&narrow_calls==0);
    REQUIRE(unmerged_calls==(inf?0u:1u)&&fused_calls==(inf?1u:0u));
}
static int equal(const blst_p1_affine *a,const blst_p1_affine *b)
{ return memcmp(a,b,sizeof(*a))==0; }
static void negate(blst_p1_affine *p) { blst_fp_cneg(&p->y,&p->y,1); }

static void check_sum(const blst_p1_affine *in,size_t n,int old_agrees)
{
    static unsigned sum_case;
    ++sum_case;
    blst_p1_affine got,want,old;
    blst_p1_affine *copy=malloc(n*sizeof(*copy));REQUIRE(copy!=NULL);
    memcpy(copy,in,n*sizeof(*copy));verify_blst_sum(&want,in,n);
    add_calls=0;REQUIRE(avxpos4_p1s_add_affine_r52(&got,in,n));
    REQUIRE(add_calls==(n==1?0:(n-1)/8+3));REQUIRE(equal(&got,&want));
    REQUIRE(!memcmp(copy,in,n*sizeof(*copy)));
    REQUIRE(avx_p1s_add_affine(in,n,&old));
    if (!equal(&old,&want)) {
        fprintf(stderr,"old aggregation mismatch: case=%u n=%zu, old_inf=%d want_inf=%d old_on_curve=%d\n",sum_case,n,blst_p1_affine_is_inf(&old),blst_p1_affine_is_inf(&want),blst_p1_affine_on_curve(&old));
        ++old_aggregate_discrepancies;
    }
    REQUIRE(equal(&old,&want)==old_agrees);
    free(copy);
}
static void aggregation(void)
{
    for (size_t n=1;n<=17;++n) check_sum(fixtures.pk,n,1);
    const size_t ns[]={31,32,33,63,64,65,127,128,129,511,512,513,1024,1025};
    for (unsigned i=0;i<sizeof(ns)/sizeof(ns[0]);++i) check_sum(fixtures.pk,ns[i],1);
    blst_p1_affine p[33],copy[33],want,got;
    for (unsigned i=0;i<33;++i) p[i]=fixtures.pk[0];
    check_sum(p,33,1);memset(p,0,sizeof(p));check_sum(p,33,1);
    for (unsigned i=0;i<33;i+=3) p[i]=fixtures.pk[i];
    check_sum(p,33,1);
    for (unsigned i=0;i<16;++i) { p[i]=fixtures.pk[i%8];if (i>=8) negate(p+i); }
    check_sum(p,16,0);
    /* Preserve the read-only R48 counterexample: its mixed ADD tests H=0
     * without R=0, incorrectly doubling the negative operand. */
    verify_blst_sum(&want,p,8);blst_p1 wrong;
    blst_p1_from_affine(&wrong,&want);blst_p1_double(&wrong,&wrong);blst_p1_cneg(&wrong,1);
    blst_p1_to_affine(&want,&wrong);REQUIRE(avx_p1s_add_affine(p,16,&got));REQUIRE(equal(&got,&want));
    REQUIRE(blst_p1_affine_on_curve(&got)&&blst_p1_affine_in_g1(&got));
    p[16]=fixtures.pk[32];check_sum(p,17,0);
    for (unsigned distance=1;distance<=4;distance*=2) {
        memset(p,0,sizeof(p));p[0]=fixtures.pk[0];p[distance]=p[0];negate(p+distance);
        check_sum(p,8,0);p[8]=fixtures.pk[2];check_sum(p,9,1);
    }
    for (unsigned i=0;i<33;++i) {
        p8_oracle seed;p8_seed(&seed,1,i*19,1);blst_p1_to_affine(p+i,&seed.p1);
    }
    check_sum(p,33,1);
    /* x=0 gives the on-curve point of order three. */
    memset(p,0,sizeof(p));p8_small(&p[0].y,2);p[1]=p[0];p[2]=p[0];
    REQUIRE(blst_p1_affine_on_curve(p)&&!blst_p1_affine_in_g1(p));
    check_sum(p,2,1);check_sum(p,3,0);check_sum(p,9,0);
    memcpy(p,fixtures.pk,sizeof(p));verify_blst_sum(&want,p,33);
    for (unsigned at=0;at<33;++at) {
        memcpy(copy,p,sizeof(p));REQUIRE(avxpos4_p1s_add_affine_r52(copy+at,copy,33));
        REQUIRE(equal(copy+at,&want));
    }
    got=fixtures.pk[0];want=got;
    REQUIRE(!avxpos4_p1s_add_affine_r52(&got,p,0));REQUIRE(equal(&got,&want));
    REQUIRE(!avxpos4_p1s_add_affine_r52(&got,NULL,1));REQUIRE(equal(&got,&want));
    REQUIRE(!avxpos4_p1s_add_affine_r52(NULL,p,1));
    REQUIRE(!avxpos4_p1s_add_affine_r52(&got,p,SIZE_MAX));REQUIRE(equal(&got,&want));
    const size_t page=(size_t)sysconf(_SC_PAGESIZE);
    void *a=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    void *b=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(a!=MAP_FAILED&&b!=MAP_FAILED);
    REQUIRE(!mprotect((char *)a+page,page,PROT_NONE)&&!mprotect((char *)b+page,page,PROT_NONE));
    blst_p1_affine *out=(blst_p1_affine *)((char *)b+page-sizeof(*out));
    for (size_t n=1;n<=17;++n) {
        blst_p1_affine *in=(blst_p1_affine *)((char *)a+page-n*sizeof(*in));
        memcpy(in,fixtures.pk,n*sizeof(*in));verify_blst_sum(&want,in,n);
        REQUIRE(avxpos4_p1s_add_affine_r52(out,in,n));REQUIRE(equal(out,&want));
    }
    REQUIRE(!munmap(a,2*page)&&!munmap(b,2*page));
}
static void check_single(const blst_p1_affine *pk,const blst_p2_affine *sig,
    const uint8_t *msg,size_t ml,const uint8_t *dst,size_t dl,const uint8_t *aug,size_t al,BLST_ERROR want)
{
    blst_p1_affine save_pk=*pk;blst_p2_affine save_sig=*sig;reset_routes();
    REQUIRE(avxpos4_single_verify_pk_in_g1(pk,sig,msg,ml,dst,dl,aug,al)==want);
    require_route(sig,want!=BLST_PK_IS_INFINITY);
    REQUIRE(avxpos4_single_verify_pk_in_g1_checked(pk,sig,msg,ml,dst,dl,aug,al)==want);
    REQUIRE(core_verify_pk_in_g1_v2(pk,sig,1,msg,ml,dst,dl,aug,al)==want);
    REQUIRE(blst_core_verify_pk_in_g1(pk,sig,1,msg,ml,dst,dl,aug,al)==want);
    REQUIRE(equal(pk,&save_pk)&&!memcmp(sig,&save_sig,sizeof(*sig)));
}
static void single_verify(void)
{
    uint8_t msg[1024],dst[512],aug[65];blst_p2_affine sig;
    for (unsigned i=0;i<sizeof(msg);++i) msg[i]=(uint8_t)(i*19+3);
    for (unsigned i=0;i<sizeof(dst);++i) dst[i]=(uint8_t)(i*13+5);
    for (unsigned i=0;i<sizeof(aug);++i) aug[i]=(uint8_t)(i*7+9);
    const size_t ml[]={0,1,31,32,33,127,255,1024},dl[]={0,43,255,256,300,512};
    for (unsigned i=0;i<sizeof(ml)/sizeof(ml[0]);++i)
        for (unsigned j=0;j<sizeof(dl)/sizeof(dl[0]);++j) {
            const uint8_t *m=ml[i]?msg:NULL,*d=dl[j]?dst:NULL;
            size_t al=(i+j)%2?sizeof(aug):0;const uint8_t *a=al?aug:NULL;
            verify_sign(&sig,&fixtures,i,1,m,ml[i],d,dl[j],a,al);
            check_single(fixtures.pk+i,&sig,m,ml[i],d,dl[j],a,al,BLST_SUCCESS);
        }
    verify_sign(&sig,&fixtures,0,1,msg,32,verify_dst,sizeof(verify_dst)-1,NULL,0);
    check_single(fixtures.pk,&sig,msg,32,verify_dst,sizeof(verify_dst)-1,NULL,0,BLST_SUCCESS);
    msg[0]^=1;check_single(fixtures.pk,&sig,msg,32,verify_dst,sizeof(verify_dst)-1,NULL,0,BLST_VERIFY_FAIL);msg[0]^=1;
    check_single(fixtures.pk,&sig,msg,32,dst,43,NULL,0,BLST_VERIFY_FAIL);
    check_single(fixtures.pk+1,&sig,msg,32,verify_dst,sizeof(verify_dst)-1,NULL,0,BLST_VERIFY_FAIL);
    blst_p1_affine infinity={0};blst_p2_affine zero_sig={0};
    check_single(&infinity,&sig,msg,32,verify_dst,sizeof(verify_dst)-1,NULL,0,BLST_PK_IS_INFINITY);
    check_single(fixtures.pk,&zero_sig,msg,32,verify_dst,sizeof(verify_dst)-1,NULL,0,BLST_VERIFY_FAIL);
    check_single(&infinity,&zero_sig,msg,32,verify_dst,sizeof(verify_dst)-1,NULL,0,BLST_PK_IS_INFINITY);
    REQUIRE(avxpos4_single_verify_pk_in_g1(NULL,&sig,msg,32,dst,43,NULL,0)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_single_verify_pk_in_g1(fixtures.pk,NULL,msg,32,dst,43,NULL,0)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_single_verify_pk_in_g1(fixtures.pk,&sig,NULL,1,dst,43,NULL,0)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_single_verify_pk_in_g1(fixtures.pk,&sig,msg,32,NULL,1,NULL,0)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_single_verify_pk_in_g1(fixtures.pk,&sig,msg,32,dst,43,NULL,1)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_single_verify_pk_in_g1(fixtures.pk,&sig,msg,SIZE_MAX,dst,43,aug,1)==BLST_BAD_ENCODING);
}
static void fast_aggregate_verify(void)
{
    const size_t ns[]={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,31,32,33,63,64,65,127,128,129,511,512,513,1024,1025};
    const uint8_t *msg=fixtures.msg[0];const size_t dl=sizeof(verify_dst)-1;
    blst_p2_affine sig,zero_sig={0};blst_p1_affine sum;
    for (unsigned i=0;i<sizeof(ns)/sizeof(ns[0]);++i) {
        size_t n=ns[i];verify_sign(&sig,&fixtures,0,n,msg,32,verify_dst,dl,NULL,0);
        reset_routes();REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1(fixtures.pk,n,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_SUCCESS);
        require_route(&sig,1);
        REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1_checked(fixtures.pk,n,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_SUCCESS);
        verify_blst_sum(&sum,fixtures.pk,n);
        REQUIRE(blst_core_verify_pk_in_g1(&sum,&sig,1,msg,32,verify_dst,dl,NULL,0)==BLST_SUCCESS);
        REQUIRE(avx_p1s_add_affine(fixtures.pk,n,&sum));
        REQUIRE(core_verify_pk_in_g1_v2(&sum,&sig,1,msg,32,verify_dst,dl,NULL,0)==BLST_SUCCESS);
        REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1(fixtures.pk,n,&sig,fixtures.msg[1],32,verify_dst,dl,NULL,0)==BLST_VERIFY_FAIL);
    }
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1(fixtures.pk,0,&zero_sig,msg,32,verify_dst,dl,NULL,0)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1_checked(fixtures.pk,0,&zero_sig,msg,32,verify_dst,dl,NULL,0)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1(NULL,1,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1(fixtures.pk,SIZE_MAX,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_BAD_ENCODING);
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1_checked(fixtures.pk,SIZE_MAX,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_BAD_ENCODING);
    blst_p1_affine p[17]={0};
    for (unsigned i=0;i<16;++i) { p[i]=fixtures.pk[i%8];if (i>=8) negate(p+i); }
    product_calls=0;
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1(p,16,&zero_sig,msg,32,verify_dst,dl,NULL,0)==BLST_PK_IS_INFINITY);
    REQUIRE(product_calls==0);
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1_checked(p,16,&zero_sig,msg,32,verify_dst,dl,NULL,0)==BLST_PK_IS_INFINITY);
    p[16]=fixtures.pk[16];verify_sign(&sig,&fixtures,16,1,msg,32,verify_dst,dl,NULL,0);
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1(p,17,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_SUCCESS);
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1_checked(p,17,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_SUCCESS);
    memset(p,0,sizeof(p));p[8]=fixtures.pk[16];
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1(p,17,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_SUCCESS);
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1_checked(p,17,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_PK_IS_INFINITY);
    memset(p,0,sizeof(p));product_calls=0;
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1(p,17,&zero_sig,msg,32,verify_dst,dl,NULL,0)==BLST_PK_IS_INFINITY);
    REQUIRE(product_calls==0);
}
static void checked_inputs(void)
{
    const uint64_t prime[6]={UINT64_C(0xb9feffffffffaaab),UINT64_C(0x1eabfffeb153ffff),UINT64_C(0x6730d2a0f6b0f624),
        UINT64_C(0x64774b84f38512bf),UINT64_C(0x4b1ba7b6434bacd7),UINT64_C(0x1a0111ea397fe69a)};
    const uint8_t *msg=fixtures.msg[0];const size_t dl=sizeof(verify_dst)-1;
    blst_p1_affine p[17];blst_p2_affine sig,other;
    verify_sign(&sig,&fixtures,0,1,msg,32,verify_dst,dl,NULL,0);memcpy(p,fixtures.pk,sizeof(p));
    memcpy(p[0].x.l,prime,sizeof(prime));
    REQUIRE(avxpos4_single_verify_pk_in_g1_checked(p,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_BAD_ENCODING);
    p[0]=fixtures.pk[0];p8_small(&p[0].x,1);p8_small(&p[0].y,1);
    REQUIRE(avxpos4_single_verify_pk_in_g1_checked(p,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_POINT_NOT_ON_CURVE);
    memset(p,0,sizeof(*p));p8_small(&p[0].y,2);
    REQUIRE(avxpos4_single_verify_pk_in_g1_checked(p,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_POINT_NOT_IN_GROUP);
    blst_p1_affine torsion=p[0];
    for (size_t n=1;n<=17;++n) {
        memcpy(p,fixtures.pk,sizeof(p));p[n-1]=torsion;
        REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1_checked(p,n,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_POINT_NOT_IN_GROUP);
    }
    /* Valid total cannot hide invalid individual keys. */
    memcpy(p,fixtures.pk,sizeof(p));p[6]=torsion;p[7]=torsion;negate(p+7);
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1_checked(p,8,&sig,msg,32,verify_dst,dl,NULL,0)==BLST_POINT_NOT_IN_GROUP);
    for (unsigned c=0;c<4;++c) {
        other=sig;blst_fp *coord=c<2?other.x.fp+c:other.y.fp+c-2;
        memcpy(coord->l,prime,sizeof(prime));
        REQUIRE(avxpos4_single_verify_pk_in_g1_checked(fixtures.pk,&other,msg,32,verify_dst,dl,NULL,0)==BLST_BAD_ENCODING);
    }
    other=sig;p8_small(&other.x.fp[0],1);
    REQUIRE(avxpos4_single_verify_pk_in_g1_checked(fixtures.pk,&other,msg,32,verify_dst,dl,NULL,0)==BLST_POINT_NOT_ON_CURVE);
    p8_oracle seed;p8_seed(&seed,2,71,1);blst_p2_to_affine(&other,&seed.p2);
    REQUIRE(!blst_p2_affine_in_g2(&other));
    REQUIRE(avxpos4_single_verify_pk_in_g1_checked(fixtures.pk,&other,msg,32,verify_dst,dl,NULL,0)==BLST_POINT_NOT_IN_GROUP);
    REQUIRE(avxpos4_fast_aggregate_verify_pk_in_g1_checked(fixtures.pk,8,&other,msg,32,verify_dst,dl,NULL,0)==BLST_POINT_NOT_IN_GROUP);
}
static void pairing_product(void)
{
    blst_p1_affine p[2]={fixtures.pk[0],fixtures.pk[0]};
    blst_p2_affine q[2]={*blst_p2_affine_generator(),*blst_p2_affine_generator()};
    REQUIRE(avxpos4_pairing_product_is_one(NULL,NULL,0));
    REQUIRE(!avxpos4_pairing_product_is_one(NULL,p,1));
    REQUIRE(!avxpos4_pairing_product_is_one(q,NULL,1));
    REQUIRE(!avxpos4_pairing_product_is_one(q,p,SIZE_MAX));
    REQUIRE(!avxpos4_pairing_product_is_one(q,p,1));negate(p+1);
    REQUIRE(avxpos4_pairing_product_is_one(q,p,2));
    blst_fp12 raw,gt;REQUIRE(!avxpos4_miller_loop_n(&raw,q,p,2));
    blst_final_exp(&gt,&raw);REQUIRE(blst_fp12_is_one(&gt));
    memset(p,0,sizeof(p));REQUIRE(avxpos4_pairing_product_is_one(q,p,2));
    p[0]=fixtures.pk[0];memset(q,0,sizeof(q));REQUIRE(avxpos4_pairing_product_is_one(q,p,2));
}
/* Direct contract of avxpos4_single_pairing_is_one(q=[H,sig], p=[pk,G1]):
 * 1 iff e(pk,H)^-1 * e(G1,sig) == 1, against BLST for finite inputs. */
static int blst_single_expect(const blst_p2_affine q[2],const blst_p1_affine p[2])
{
    blst_fp12 acc=*blst_fp12_one(),term;blst_p1_affine pn=p[0];negate(&pn);
    if (!blst_p2_affine_is_inf(&q[0])) { blst_miller_loop(&term,&q[0],&pn);blst_fp12_mul(&acc,&acc,&term); }
    if (!blst_p2_affine_is_inf(&q[1])) { blst_miller_loop(&term,&q[1],&p[1]);blst_fp12_mul(&acc,&acc,&term); }
    blst_final_exp(&term,&acc);return blst_fp12_is_one(&term);
}
static void single_pairing_direct(void)
{
    const blst_p2_affine inf2={0};const blst_p1_affine inf1={0};
    for (unsigned k=0;k<8;++k) {
        byte scalar[32]={0};scalar[0]=(byte)(3+k);scalar[5]=(byte)(0x5a^k);
        blst_p1 a1;blst_p2 a2;blst_p1_mult(&a1,blst_p1_generator(),scalar,256);
        blst_p2_mult(&a2,blst_p2_generator(),scalar,256);
        blst_p1_affine pk;blst_p2_affine sig;blst_p1_to_affine(&pk,&a1);blst_p2_to_affine(&sig,&a2);
        blst_p2_affine q[2]={*blst_p2_affine_generator(),sig};
        blst_p1_affine p[2]={pk,*blst_p1_affine_generator()};
        /* e(aG1,G2)^-1 e(G1,aG2) = 1 */
        reset_routes();REQUIRE(blst_single_expect(q,p)==1&&avxpos4_single_pairing_is_one(q,p)==1);require_route(&sig,1);
        blst_p1_affine wrong[2]={fixtures.pk[k],p[1]};
        REQUIRE(blst_single_expect(q,wrong)==0&&avxpos4_single_pairing_is_one(q,wrong)==0);
        /* Infinite signature: fused n=1 on (H,pk); finite pk never verifies. */
        blst_p2_affine qs[2]={q[0],inf2};
        reset_routes();REQUIRE(blst_single_expect(qs,p)==0&&avxpos4_single_pairing_is_one(qs,p)==0);require_route(&inf2,1);
        /* Degenerate infinite H: generic infinity-filtering product, as BLST. */
        blst_p2_affine qh[2]={inf2,sig},qhh[2]={inf2,inf2};
        REQUIRE(blst_single_expect(qh,p)==0&&avxpos4_single_pairing_is_one(qh,p)==0);
        REQUIRE(blst_single_expect(qhh,p)==1&&avxpos4_single_pairing_is_one(qhh,p)==1);
        /* Contract: infinite pk or G1, and NULL, fail. */
        blst_p1_affine p0[2]={inf1,p[1]},p1[2]={pk,inf1};
        REQUIRE(avxpos4_single_pairing_is_one(q,p0)==0&&avxpos4_single_pairing_is_one(q,p1)==0);
        REQUIRE(avxpos4_single_pairing_is_one(NULL,p)==0&&avxpos4_single_pairing_is_one(q,NULL)==0);
    }
}
int main(void)
{
    __builtin_cpu_init();if (!__builtin_cpu_supports("avx512ifma")) return 77;
verify_make_fixtures(&fixtures);
    aggregation();single_verify();fast_aggregate_verify();checked_inputs();pairing_product();single_pairing_direct();
    REQUIRE(old_aggregate_discrepancies==7);
    printf("PASS SingleVerify/FAV: %u assertions; BLST oracle and regular-input original R48 control agreement, n=1..17 and boundaries through 1025, full-curve aggregation, aliases/guard pages, variable message/DST/augmentation, malformed/group/infinity/cancellation inputs, R52 production pairing dispatch with exact R48 Single/FAV branch counters, direct single-pairing contract vs BLST; %u known read-only R48 aggregation counterexamples reproduced\n",assertions,old_aggregate_discrepancies);
    return 0;
}
