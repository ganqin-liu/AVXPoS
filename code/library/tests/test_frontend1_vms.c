#define _GNU_SOURCE
#include "avxpos4_vms8.h"
#include "avxpos4_frontend2.h"
#include "avxpos4_frontend4.h"
#include "avxpos4_hash2.h"
#include "avxpos4_pmul2.h"
#include "avxpos4_hash4.h"
#include "avxpos4_pmul4.h"
#include "avxpos4_pairing.h"
#include "../bench/vms8_prefrontend1.h"
#include "../src/optimization_config.h"
#include "../src/host_profile.h"
#include "../src/frontend1_config.h"
#include "../src/frontend1_compat.h"
#include "avxpos4_hash1.h"
#define VMS8_FIXTURE_COUNT 69
#include "vms8_fixtures.h"
#include "subgroup8_fixtures.h"
#include <sys/mman.h>
#include <unistd.h>
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL frontend1 VMS line %d: %s\n",__LINE__,#x);exit(1); } } while (0)
enum {D,S1,S2,H,P1,P2,SUM,STAGES};
static size_t single[STAGES],stages[3][STAGES],miller_calls,miller_pairs,final_calls;
static unsigned checks;
#include "backend_native_wrap.h"
int __real_avxpos4_miller_loop_n(blst_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
int __wrap_avxpos4_miller_loop_n(blst_fp12 *o,const blst_p2_affine *q,const blst_p1_affine *p,size_t n)
{ ++miller_calls;miller_pairs+=n;return __real_avxpos4_miller_loop_n(o,q,p,n); }
int __real_avxpos4_fp12_finalverify(const blst_fp12 *,const blst_fp12 *);
int __wrap_avxpos4_fp12_finalverify(const blst_fp12 *a,const blst_fp12 *b)
{ ++final_calls;return __real_avxpos4_fp12_finalverify(a,b); }
uint64_t __real_avxpos4_p2s_uncompress_batch2_v2x(blst_p2_affine *,const uint8_t *,size_t);
uint64_t __wrap_avxpos4_p2s_uncompress_batch2_v2x(blst_p2_affine *o,const uint8_t *p,size_t n)
{ REQUIRE(n<=2);++stages[0][D];return __real_avxpos4_p2s_uncompress_batch2_v2x(o,p,n); }
uint64_t __real_avxpos4_p1_affines_groupcheck_batch2(const blst_p1_affine *,size_t);
uint64_t __wrap_avxpos4_p1_affines_groupcheck_batch2(const blst_p1_affine *p,size_t n)
{ REQUIRE(n==2||n==1);++stages[0][S1];return __real_avxpos4_p1_affines_groupcheck_batch2(p,n); }
int __real_avxpos4_p1_affine_pmul2(blst_p1 [2],const blst_p1_affine [2],const uint8_t *const [2],size_t);
int __wrap_avxpos4_p1_affine_pmul2(blst_p1 o[2],const blst_p1_affine p[2],const uint8_t *const r[2],size_t bits)
{ REQUIRE(bits==64);++stages[0][P1];return __real_avxpos4_p1_affine_pmul2(o,p,r,bits); }
uint64_t __real_avxpos4_p2_affines_groupcheck_batch2(const blst_p2_affine *,size_t);
uint64_t __wrap_avxpos4_p2_affines_groupcheck_batch2(const blst_p2_affine *p,size_t n)
{ REQUIRE(n==2||n==1);++stages[0][S2];return __real_avxpos4_p2_affines_groupcheck_batch2(p,n); }
int __real_avxpos4_p2_affine_pmul2(blst_p2 [2],const blst_p2_affine [2],const uint8_t *const [2],size_t);
int __wrap_avxpos4_p2_affine_pmul2(blst_p2 o[2],const blst_p2_affine p[2],const uint8_t *const r[2],size_t bits)
{ REQUIRE(bits==64);++stages[0][P2];return __real_avxpos4_p2_affine_pmul2(o,p,r,bits); }
void __real_avxpos4_hash_to_g2_2x(blst_p2 [2],const unsigned char *const [2],const size_t [2],const unsigned char *,size_t,const unsigned char *const [2],const size_t [2]);
void __wrap_avxpos4_hash_to_g2_2x(blst_p2 o[2],const unsigned char *const m[2],const size_t l[2],const unsigned char *d,size_t dl,const unsigned char *const a[2],const size_t al[2])
{ ++stages[0][H];for (unsigned i=0;i<2;++i) REQUIRE(l[i]==32);__real_avxpos4_hash_to_g2_2x(o,m,l,d,dl,a,al); }
uint64_t __real_avxpos4_p2s_uncompress_batch4_v4x(blst_p2_affine *,const uint8_t *,size_t);
uint64_t __wrap_avxpos4_p2s_uncompress_batch4_v4x(blst_p2_affine *o,const uint8_t *p,size_t n)
{ REQUIRE(n<=4);++stages[1][D];return __real_avxpos4_p2s_uncompress_batch4_v4x(o,p,n); }
uint64_t __real_avxpos4_p1_affines_groupcheck_batch4(const blst_p1_affine *,size_t);
uint64_t __wrap_avxpos4_p1_affines_groupcheck_batch4(const blst_p1_affine *p,size_t n)
{ REQUIRE(n==4||n==1);++stages[1][S1];return __real_avxpos4_p1_affines_groupcheck_batch4(p,n); }
int __real_avxpos4_p1_affine_pmul4(blst_p1 [4],const blst_p1_affine [4],const uint8_t *const [4],size_t);
int __wrap_avxpos4_p1_affine_pmul4(blst_p1 o[4],const blst_p1_affine p[4],const uint8_t *const r[4],size_t bits)
{ REQUIRE(bits==64);++stages[1][P1];return __real_avxpos4_p1_affine_pmul4(o,p,r,bits); }
uint64_t __real_avxpos4_p2_affines_groupcheck_batch4(const blst_p2_affine *,size_t);
uint64_t __wrap_avxpos4_p2_affines_groupcheck_batch4(const blst_p2_affine *p,size_t n)
{ REQUIRE(n==4);++stages[1][S2];return __real_avxpos4_p2_affines_groupcheck_batch4(p,n); }
int __real_avxpos4_p2_affine_pmul4(blst_p2 [4],const blst_p2_affine [4],const uint8_t *const [4],size_t);
int __wrap_avxpos4_p2_affine_pmul4(blst_p2 o[4],const blst_p2_affine p[4],const uint8_t *const r[4],size_t bits)
{ REQUIRE(bits==64);++stages[1][P2];return __real_avxpos4_p2_affine_pmul4(o,p,r,bits); }
void __real_avxpos4_hash_to_g2_4x(blst_p2 [4],const unsigned char *const [4],const size_t [4],const unsigned char *,size_t,const unsigned char *const [4],const size_t [4]);
void __wrap_avxpos4_hash_to_g2_4x(blst_p2 o[4],const unsigned char *const m[4],const size_t l[4],const unsigned char *d,size_t dl,const unsigned char *const a[4],const size_t al[4])
{ ++stages[1][H];for (unsigned i=0;i<4;++i) REQUIRE(l[i]==32);__real_avxpos4_hash_to_g2_4x(o,m,l,d,dl,a,al); }
uint64_t __real_avxpos4_p2s_uncompress_batch8_v8x(blst_p2_affine *,const uint8_t *,size_t);
uint64_t __wrap_avxpos4_p2s_uncompress_batch8_v8x(blst_p2_affine *o,const uint8_t *p,size_t n)
{ REQUIRE(n<=8);++stages[2][D];return __real_avxpos4_p2s_uncompress_batch8_v8x(o,p,n); }
uint64_t __real_avxpos4_p1_affines_groupcheck_batch8(const blst_p1_affine *,size_t);
uint64_t __wrap_avxpos4_p1_affines_groupcheck_batch8(const blst_p1_affine *p,size_t n)
{ REQUIRE(n==8);++stages[2][S1];return __real_avxpos4_p1_affines_groupcheck_batch8(p,n); }
int __real_avxpos4_p1_affine_pmul8(blst_p1 [8],const blst_p1_affine [8],const uint8_t *const [8],size_t);
int __wrap_avxpos4_p1_affine_pmul8(blst_p1 o[8],const blst_p1_affine p[8],const uint8_t *const r[8],size_t bits)
{ REQUIRE(bits==64);++stages[2][P1];return __real_avxpos4_p1_affine_pmul8(o,p,r,bits); }
uint64_t __real_avxpos4_p2_affines_groupcheck_batch8(const blst_p2_affine *,size_t);
uint64_t __wrap_avxpos4_p2_affines_groupcheck_batch8(const blst_p2_affine *p,size_t n)
{ REQUIRE(n==8);++stages[2][S2];return __real_avxpos4_p2_affines_groupcheck_batch8(p,n); }
int __real_avxpos4_p2_affine_pmul8(blst_p2 [8],const blst_p2_affine [8],const uint8_t *const [8],size_t);
int __wrap_avxpos4_p2_affine_pmul8(blst_p2 o[8],const blst_p2_affine p[8],const uint8_t *const r[8],size_t bits)
{ REQUIRE(bits==64);++stages[2][P2];return __real_avxpos4_p2_affine_pmul8(o,p,r,bits); }
void __real_avxpos4_hash_to_g2_8x(blst_p2 [8],const unsigned char *const [8],const size_t [8],const unsigned char *,size_t,const unsigned char *const [8],const size_t [8]);
void __wrap_avxpos4_hash_to_g2_8x(blst_p2 o[8],const unsigned char *const m[8],const size_t l[8],const unsigned char *d,size_t dl,const unsigned char *const a[8],const size_t al[8])
{ ++stages[2][H];for (unsigned i=0;i<8;++i) REQUIRE(l[i]==32);__real_avxpos4_hash_to_g2_8x(o,m,l,d,dl,a,al); }
int __real_avxpos4_p2_affine_pmul_sum4(blst_p2 *,const blst_p2_affine [4],const uint8_t *const [4],size_t);
int __wrap_avxpos4_p2_affine_pmul_sum4(blst_p2 *o,const blst_p2_affine p[4],const uint8_t *const r[4],size_t bits)
{ REQUIRE(bits==64);++stages[1][SUM];return __real_avxpos4_p2_affine_pmul_sum4(o,p,r,bits); }
int __real_avxpos4_p2_affine_pmul_sum2(blst_p2 *,const blst_p2_affine [2],const uint8_t *const [2],size_t);
int __wrap_avxpos4_p2_affine_pmul_sum2(blst_p2 *o,const blst_p2_affine p[2],const uint8_t *const r[2],size_t bits)
{ REQUIRE(bits==64);++stages[0][SUM];return __real_avxpos4_p2_affine_pmul_sum2(o,p,r,bits); }
BLST_ERROR __real_blst_p2_uncompress(blst_p2_affine *,const uint8_t *);
BLST_ERROR __wrap_blst_p2_uncompress(blst_p2_affine *o,const uint8_t *p)
{ ++single[D];return __real_blst_p2_uncompress(o,p); }
uint64_t __real_avxpos4_p1_affine_groupcheck1_compat(const blst_p1_affine *);
uint64_t __wrap_avxpos4_p1_affine_groupcheck1_compat(const blst_p1_affine *p)
{ ++single[S1];return __real_avxpos4_p1_affine_groupcheck1_compat(p); }
uint64_t __real_avxpos4_p2_affine_groupcheck1_compat(const blst_p2_affine *);
uint64_t __wrap_avxpos4_p2_affine_groupcheck1_compat(const blst_p2_affine *p)
{ ++single[S2];return __real_avxpos4_p2_affine_groupcheck1_compat(p); }
void __real_avxpos4_p1_affine_pmul1_compat(blst_p1 *,const blst_p1_affine *,const uint8_t *,size_t);
void __wrap_avxpos4_p1_affine_pmul1_compat(blst_p1 *o,const blst_p1_affine *p,const uint8_t *r,size_t bits)
{ REQUIRE(bits==64);++single[P1];__real_avxpos4_p1_affine_pmul1_compat(o,p,r,bits); }
void __real_avxpos4_p2_affine_pmul1_compat(blst_p2 *,const blst_p2_affine *,const uint8_t *,size_t);
void __wrap_avxpos4_p2_affine_pmul1_compat(blst_p2 *o,const blst_p2_affine *p,const uint8_t *r,size_t bits)
{ REQUIRE(bits==64);++single[P2];__real_avxpos4_p2_affine_pmul1_compat(o,p,r,bits); }
void __real_avxpos4_hash_to_g2_1x(blst_p2 *,const unsigned char *,size_t,const unsigned char *,size_t,const unsigned char *,size_t);
void __wrap_avxpos4_hash_to_g2_1x(blst_p2 *o,const unsigned char *m,size_t l,const unsigned char *d,size_t dl,const unsigned char *a,size_t al)
{ REQUIRE(l==32);++single[H];__real_avxpos4_hash_to_g2_1x(o,m,l,d,dl,a,al); }
static BLST_ERROR accumulate(unsigned route,blst_pairing *ctx,const vms8_fixtures *f,size_t offset,size_t n,unsigned flags)
{
    if (route==0) return avxpos4_vms8_accumulate(ctx,f->pk+offset,flags&1,f->sig[offset],flags&2,f->msg[offset],f->scalar[offset],n);
    return avxpos4_vms8_prefrontend1_accumulate(ctx,f->pk+offset,flags&1,f->sig[offset],flags&2,f->msg[offset],f->scalar[offset],n);
}
static int finalize(unsigned route,const blst_pairing *ctx)
{ return route==0?avxpos4_vms8_finalverify(ctx):avxpos4_vms8_prefrontend1_finalverify(ctx); }
static void commit(unsigned route,blst_pairing *ctx)
{ if (route==0) avxpos4_vms8_commit(ctx);else avxpos4_vms8_prefrontend1_commit(ctx); }
static void expected_dispatch(unsigned route,size_t n,unsigned flags)
{
    size_t expected[3][STAGES]={{0}},one[STAGES]={0},ne[4][STAGES]={{0}},calls=0;
    unsigned fused=!route && AVXPOS4_OPT_STAGE_FUSION && AVXPOS4_OPT_PMUL_SUM2 && AVXPOS4_OPT_PMUL_SUM4 && AVXPOS4_FRONTEND1_SUBGROUP_G1 && AVXPOS4_FRONTEND1_SUBGROUP_G2 && AVXPOS4_FRONTEND1_PMUL_G1 && AVXPOS4_FRONTEND1_PMUL_G2;
    for (size_t done=0;done<n;) {
        size_t chunk=n-done;if (chunk>64) chunk=64;
        for (size_t base=0;base<chunk;) {
            size_t take=chunk-base,limit=8;if (take>limit) take=limit;
            if (take>=2) {
                unsigned width=take>=5?2:take>=3?1:0;
                expected[width][D]++;
                expected[width][S1]+=!!(flags&1);expected[width][S2]+=!!(flags&2);
                expected[take>=6?2:take>=3?1:0][H]++;expected[width][P1]++;
                if (take>=7) expected[2][P2]++;
                else if (take>=3) expected[1][AVXPOS4_OPT_PMUL_SUM4?SUM:P2]++;
                if (take==2||take==6) expected[0][AVXPOS4_OPT_PMUL_SUM2?SUM:P2]++;
            }
            if (take==1) {
                ++one[D];
                if (!route) {
                    one[S1]+=AVXPOS4_FRONTEND1_SUBGROUP_G1 && !!(flags&1);
                    one[S2]+=AVXPOS4_FRONTEND1_SUBGROUP_G2 && !!(flags&2);
                    one[P1]+=AVXPOS4_FRONTEND1_PMUL_G1;
                }
            }
            if (!route && (take==1||take==5)) {
                one[H]+=AVXPOS4_FRONTEND1_HASH;one[P2]+=AVXPOS4_FRONTEND1_PMUL_G2;
            }
            if (fused) {
                unsigned w=take>=5?3:take>=3?2:take==2?1:0;
                ++calls;
                if (take>1) {
                    ++ne[w][D];
                    ne[w][S1]+=!!(flags&1);ne[w][S2]+=!!(flags&2);++ne[w][P1];
                    if (take>=7) { ++ne[3][P2];ne[3][SUM]+=!!AVXPOS4_OPT_PMUL_SUM8; }
                    else {
                        unsigned sw=take>=3?2:1;
                        ++ne[sw][P2];++ne[sw][SUM];
                        if (take==5) --one[P2]; /* R52 projective tail, no compat call. */
                        if (take==6) { ++ne[1][P2];++ne[1][SUM]; }
                    }
                }
            } else if (!route && AVXPOS4_OPT_PMUL_SUM8 && take>=7) {
                --expected[2][P2];++expected[2][SUM];
            }
#if AVXPOS4_OPT_MEASURED_TAILS
            /* Measured tail widths of the production route (paper revision): G2 subgroup 5 -> 4+1 and 6 -> 4+2,
             * G1 pmul 5 -> 4+1, RO hash 6 -> 4+2. The singleton parts always use the compat entry points. */
            if (!route && !fused) {
                const unsigned zen5=avxpos4_host_profile()==AVXPOS4_HOST_ZEN5;
                if (take==5) {
                    if (flags&2) { --expected[2][S2];++expected[1][S2];++one[S2]; }
                    if (!zen5) { --expected[2][P1];++expected[1][P1];++one[P1]; }
                    else { --expected[1][H];++expected[2][H];one[H]-=AVXPOS4_FRONTEND1_HASH; }
                }
                if (take==6) {
                    if (flags&2) { --expected[2][S2];++expected[1][S2];++expected[0][S2]; }
                    if (!zen5) { --expected[2][H];++expected[1][H];++expected[0][H]; }
                }
            }
#endif
            base+=take;
        }
        done+=chunk;
    }
    if (fused) {
        for (unsigned w=0;w<3;++w) for (unsigned op=0;op<STAGES;++op) if (op!=H) expected[w][op]=0;
    }
    if (frontend_calls!=calls || memcmp(native_stages,ne,sizeof(ne))) {
        fprintf(stderr,"native dispatch mismatch route=%u n=%zu flags=%u calls=%zu expected=%zu\n",route,n,flags,frontend_calls,calls);
        for (unsigned w=0;w<4;++w) for (unsigned op=0;op<STAGES;++op)
            if (native_stages[w][op]!=ne[w][op]) fprintf(stderr,"native width=%u stage=%u got=%zu expected=%zu\n",1u<<w,op,native_stages[w][op],ne[w][op]);
        REQUIRE(0);
    }
    if (memcmp(stages,expected,sizeof(stages))) {
        fprintf(stderr,"dispatch mismatch route=%u n=%zu flags=%u\n",route,n,flags);
        for (unsigned w=0;w<3;++w) for (unsigned op=0;op<STAGES;++op)
            if (stages[w][op]!=expected[w][op]) fprintf(stderr,"width=%u stage=%u got=%zu expected=%zu\n",2u<<w,op,stages[w][op],expected[w][op]);
        REQUIRE(0);
    }
    for (unsigned op=0;op<STAGES;++op) if (single[op]!=one[op]) {
        fprintf(stderr,"singleton dispatch route=%u n=%zu stage=%u got=%zu expected=%zu\n",route,n,op,single[op],one[op]);REQUIRE(0);
    }
    REQUIRE(miller_calls==(n+63)/64 && miller_pairs==n && final_calls==0);
}
static void compare(const vms8_fixtures *f,size_t n,unsigned flags,int valid,BLST_ERROR error,int legacy)
{
    (void)legacy;
    for (unsigned route=0;route<2;++route) {
        memset(single,0,sizeof(single));memset(native_stages,0,sizeof(native_stages));frontend_calls=0;
        blst_pairing *ctx=vms8_context();memset(stages,0,sizeof(stages));miller_calls=miller_pairs=final_calls=0;
        BLST_ERROR e=accumulate(route,ctx,f,0,n,flags);
        if (e!=error) fprintf(stderr,"error mismatch route=%u n=%zu flags=%u checks=%u got=%d expected=%d\n",route,n,flags,checks,e,error);
        REQUIRE(e==error);
        if (!e) {
            expected_dispatch(route,n,flags);commit(route,ctx);
            REQUIRE(!!finalize(route,ctx)==valid);REQUIRE(final_calls==1);
        }
        free(ctx);++checks;
    }

}
static void cancellation(const vms8_fixtures *good)
{
    vms8_fixtures f=*good;blst_p1 pk;blst_p2 sig;blst_p2_affine affine;
    blst_p1_from_affine(&pk,good->pk);blst_p1_cneg(&pk,1);
    REQUIRE(!blst_p2_uncompress(&affine,good->sig[0]));blst_p2_from_affine(&sig,&affine);blst_p2_cneg(&sig,1);
    for (unsigned i=0;i<64;++i) {
        f.pk[i]=good->pk[0];memcpy(f.sig[i],good->sig[0],96);memcpy(f.msg[i],good->msg[0],32);
        memset(f.scalar[i],0,8);f.scalar[i][0]=1;
        if (i&1) { blst_p1_to_affine(f.pk+i,&pk);blst_p2_compress(f.sig[i],&sig); }
    }
    const size_t ns[]={2,4,6,8,10,12,14,16,32,64};
    for (unsigned j=0;j<sizeof(ns)/sizeof(ns[0]);++j) for (unsigned flags=0;flags<4;++flags) compare(&f,ns[j],flags,1,BLST_SUCCESS,0);
    const unsigned zero_tail[]={1,3,5,9,13,17,21,65,69};
    for (unsigned j=0;j<sizeof(zero_tail)/sizeof(*zero_tail);++j) {
        unsigned n=zero_tail[j];vms8_fixtures z=*good;
        for (unsigned i=0;i<n;++i) memset(z.scalar[i],0,8);
        compare(&z,n,3,1,BLST_SUCCESS,1);
    }
    memset(f.scalar[2],0,8);compare(&f,3,3,1,BLST_SUCCESS,0);f.scalar[2][0]=1;
    for (unsigned route=0;route<2;++route) {
        blst_pairing *a=vms8_context(),*b=vms8_context();
        /* First four inputs are equal, then the next four are their negatives. */
        for (unsigned i=0;i<4;++i) { f.pk[i]=good->pk[0];memcpy(f.sig[i],good->sig[0],96); }
        for (unsigned i=4;i<8;++i) { blst_p1_to_affine(f.pk+i,&pk);blst_p2_compress(f.sig[i],&sig); }
        REQUIRE(!accumulate(route,a,&f,0,4,3));REQUIRE(finalize(route,a));
        REQUIRE(!accumulate(route,a,&f,4,4,3));REQUIRE(finalize(route,a));++checks;
        blst_pairing_init(a,1,vms8_dst,sizeof(vms8_dst)-1);
        REQUIRE(!accumulate(route,a,&f,0,4,3));REQUIRE(!accumulate(route,b,&f,4,4,3));
        commit(route,a);commit(route,b);REQUIRE(!blst_pairing_merge(a,b));REQUIRE(finalize(route,a));++checks;
        free(a);free(b);
    }
}
static void contexts(const vms8_fixtures *f)
{
    for (unsigned route=0;route<2;++route) {
        blst_pairing *a=vms8_context(),*b=vms8_context();blst_p2_affine sig;
        REQUIRE(!finalize(route,a));REQUIRE(!blst_p2_uncompress(&sig,f->sig[0]));
        REQUIRE(!blst_pairing_aggregate_pk_in_g1(a,f->pk,&sig,f->msg[0],32,NULL,0));
        REQUIRE(!finalize(route,a));REQUIRE(!accumulate(route,a,f,1,12,3));REQUIRE(finalize(route,a));++checks;
        REQUIRE(!accumulate(1-route,b,f,13,17,3));commit(route,a);commit(1-route,b);
        REQUIRE(!blst_pairing_merge(a,b));REQUIRE(finalize(route,a));++checks;free(a);free(b);
        a=vms8_context();REQUIRE(!blst_pairing_aggregate_pk_in_g1(a,f->pk,&sig,f->msg[0],32,NULL,0));commit(route,a);
        blst_fp12 gt;blst_aggregated_in_g2(&gt,&sig);
        REQUIRE(route?avxpos4_vms8_prefrontend1_finalverify_with_gt(a,&gt):avxpos4_vms8_finalverify_with_gt(a,&gt));++checks;free(a);
        a=vms8_context();uint8_t zero[1]={0};
        REQUIRE(blst_pairing_aggregate_pk_in_g2(a,NULL,NULL,zero,0,NULL,0)==BLST_SUCCESS);
        REQUIRE(accumulate(route,a,f,0,4,3)==BLST_AGGR_TYPE_MISMATCH);++checks;free(a);
    }
}
static void guarded(const vms8_fixtures *f)
{
    size_t page=(size_t)sysconf(_SC_PAGESIZE);const unsigned ns[]={1,2,3,4,5,6,9,13,17,21,63,64,65,69};
    for (unsigned j=0;j<sizeof(ns)/sizeof(ns[0]);++j) {
        unsigned n=ns[j];void *mem[4],*ptr[4];size_t sizes[4]={n*sizeof(blst_p1_affine),n*96,n*32,n*8},allocation[4];
        const void *input[4]={f->pk,f->sig,f->msg,f->scalar};
        for (unsigned k=0;k<4;++k) {
            allocation[k]=((sizes[k]+page-1)/page+1)*page;
            mem[k]=mmap(NULL,allocation[k],PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);REQUIRE(mem[k]!=MAP_FAILED);
            uint8_t *end=(uint8_t *)mem[k]+allocation[k]-page;REQUIRE(!mprotect(end,page,PROT_NONE));ptr[k]=end-sizes[k];memcpy(ptr[k],input[k],sizes[k]);
        }
        for (unsigned route=0;route<2;++route) {
            blst_pairing *ctx=vms8_context();BLST_ERROR e=route?
                avxpos4_vms8_prefrontend1_accumulate(ctx,ptr[0],1,ptr[1],1,ptr[2],ptr[3],n):avxpos4_vms8_accumulate(ctx,ptr[0],1,ptr[1],1,ptr[2],ptr[3],n);
            REQUIRE(!e && finalize(route,ctx));++checks;free(ctx);
        }
        for (unsigned k=0;k<4;++k) REQUIRE(!munmap(mem[k],allocation[k]));
    }
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    vms8_fixtures good,work;vms8_make_fixtures(&good);
    for (unsigned n=1;n<=23;++n) for (unsigned flags=0;flags<4;++flags) compare(&good,n,flags,1,BLST_SUCCESS,1);
    const unsigned ns[]={31,32,33,63,64,65,69};
    for (unsigned j=0;j<sizeof(ns)/sizeof(ns[0]);++j) for (unsigned flags=0;flags<4;++flags) compare(&good,ns[j],flags,1,BLST_SUCCESS,1);
    for (unsigned n=2;n<=7;++n) for (unsigned lane=0;lane<n;++lane) {
        work=good;work.sig[lane][0]&=0x7f;compare(&work,n,3,0,BLST_BAD_ENCODING,1);
        work=good;memset(work.sig[lane],0,96);work.sig[lane][0]=0xc0;compare(&work,n,3,0,BLST_POINT_NOT_IN_GROUP,1);
        work=good;memset(work.pk+lane,0,sizeof(work.pk[lane]));compare(&work,n,3,0,BLST_POINT_NOT_IN_GROUP,1);
        p8_oracle p;sg8_torsion(&p,1,lane&1?3:11);work=good;blst_p1_to_affine(work.pk+lane,&p.p1);compare(&work,n,3,0,BLST_POINT_NOT_IN_GROUP,1);
        sg8_torsion(&p,2,lane&1?13:23);work=good;blst_p2_compress(work.sig[lane],&p.p2);compare(&work,n,3,0,BLST_POINT_NOT_IN_GROUP,1);
    }
    for (unsigned pattern=0;pattern<4;++pattern) {
        work=good;for (unsigned i=0;i<69;++i) { memset(work.scalar[i],pattern==0?0:pattern==1?255:pattern==2?0xaa:0,8);if (pattern==3) work.scalar[i][0]=(uint8_t)(i%7); }
        const unsigned weights[]={1,2,3,4,5,6,7,9,13,17,21,65,69};
        for (unsigned j=0;j<sizeof(weights)/sizeof(*weights);++j) compare(&work,weights[j],3,1,BLST_SUCCESS,1);
    }
    work=good;work.msg[2][1]^=1;compare(&work,4,3,0,BLST_SUCCESS,1);
    work=good;work.pk[1]=work.pk[2];compare(&work,3,3,0,BLST_SUCCESS,1);
    /* Mixed 3/5/7 tails retain finite-only
     * predicates independently under each group-check flag. */
    for (unsigned n=3;n<=23;n+=2) if (n%8!=1) {
        for (unsigned flags=1;flags<4;++flags) {
            if (flags&1) {
                work=good;memset(work.pk+n-1,0,sizeof(work.pk[0]));compare(&work,n,flags,0,BLST_POINT_NOT_IN_GROUP,1);
                p8_oracle p;sg8_torsion(&p,1,3);blst_p1_to_affine(work.pk+n-1,&p.p1);compare(&work,n,flags,0,BLST_POINT_NOT_IN_GROUP,1);
            }
            if (flags&2) {
                work=good;memset(work.sig[n-1],0,96);work.sig[n-1][0]=0xc0;compare(&work,n,flags,0,BLST_POINT_NOT_IN_GROUP,1);
            }
        }
    }
    const unsigned singleton_sizes[]={1,9,17,65};
    for (unsigned j=0;j<sizeof(singleton_sizes)/sizeof(*singleton_sizes);++j) {
        unsigned n=singleton_sizes[j];
        for (unsigned flags=0;flags<4;++flags) {
            work=good;memset(work.pk+n-1,0,sizeof(work.pk[0]));compare(&work,n,flags,0,BLST_SUCCESS,1);
            p8_oracle p;sg8_torsion(&p,1,3);blst_p1_to_affine(work.pk+n-1,&p.p1);
            compare(&work,n,flags,0,BLST_SUCCESS,1);
            blst_p1_cneg(&p.p1,1);blst_p1_to_affine(work.pk+n-1,&p.p1);compare(&work,n,flags,0,BLST_SUCCESS,1);
            sg8_torsion(&p,1,11);work=good;blst_p1_to_affine(work.pk+n-1,&p.p1);
            compare(&work,n,flags,0,flags&1?BLST_POINT_NOT_IN_GROUP:BLST_SUCCESS,1);
            work=good;memset(work.sig[n-1],0,96);work.sig[n-1][0]=0xc0;
            compare(&work,n,flags,0,flags&2?BLST_POINT_NOT_IN_GROUP:BLST_SUCCESS,1);
            for (unsigned order=13;order<=23;order+=10) {
                sg8_torsion(&p,2,order);work=good;blst_p2_compress(work.sig[n-1],&p.p2);
                compare(&work,n,flags,0,flags&2?BLST_POINT_NOT_IN_GROUP:BLST_SUCCESS,1);
            }
        }
    }
    cancellation(&good);contexts(&good);guarded(&good);
    for (unsigned route=0;route<2;++route) {
        blst_pairing *ctx=vms8_context();REQUIRE(accumulate(route,ctx,&good,0,0,3)==BLST_BAD_ENCODING);
        REQUIRE(accumulate(route,NULL,&good,0,4,3)==BLST_BAD_ENCODING);REQUIRE(!finalize(route,NULL));free(ctx);
    }
    printf("PASS frontend1 VMS: %u route/context comparisons, n=1..23/31/32/33/63/64/65/69, four independent group-check flags, actual 1x/2x/4x/8x dispatch and <=64 Miller chunks, malformed/small-order/infinity/zero/opposite/full cancellation, pending flush/merge/external GT and guard pages\n",checks);
    return 0;
}
