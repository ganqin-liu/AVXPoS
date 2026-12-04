#define _GNU_SOURCE
#include "avxpos4_pairing.h"
#include "../src/pairing_r52_internal.h"
#include "fp12_avx.h"
#include <gmp.h>
#include <pthread.h>
#include <stdint.h>
#include "../src/host_profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
static uint64_t state=UINT64_C(0xa632b750817dc9e4);
static unsigned checks;
static unsigned narrow_calls[4],final_calls;
static unsigned wide_calls[3];
static unsigned blst_muls;
void __real_blst_fp12_mul(blst_fp12 *,const blst_fp12 *,const blst_fp12 *);
void __wrap_blst_fp12_mul(blst_fp12 *o,const blst_fp12 *a,const blst_fp12 *b)
{ ++blst_muls;__real_blst_fp12_mul(o,a,b); }
int __real_r52_miller_narrow(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
void __real_r52_fp12_final_exp(r52_fp12 *,const r52_fp12 *);
int __wrap_r52_miller_narrow(r52_fp12 *o,const blst_p2_affine *q,const blst_p1_affine *p,size_t n)
{ REQUIRE(n<=3);++narrow_calls[n];return __real_r52_miller_narrow(o,q,p,n); }
void __wrap_r52_fp12_final_exp(r52_fp12 *o,const r52_fp12 *a)
{ ++final_calls;__real_r52_fp12_final_exp(o,a); }
/* Final-exponent route (R48 final_exp_vec): ten packed count-1 cyclotomic
 * squares, no scalar cyclotomic square, one BLST Fp2 inversion. */
static unsigned scalar_cyclo,packed_cyclo,packed_cyclo_runs,fp2_inverses;
void __real_r52_fp12_cyclo_sqr(r52_fp12 *,const r52_fp12 *);
void __wrap_r52_fp12_cyclo_sqr(r52_fp12 *o,const r52_fp12 *a)
{ ++scalar_cyclo;__real_r52_fp12_cyclo_sqr(o,a); }
void __real_r52_fp12_cyclo_sqr_n(r52_fp12 *,const r52_fp12 *,unsigned);
void __wrap_r52_fp12_cyclo_sqr_n(r52_fp12 *o,const r52_fp12 *a,unsigned count)
{ ++packed_cyclo;if (count!=1) ++packed_cyclo_runs;__real_r52_fp12_cyclo_sqr_n(o,a,count); }
void __real_blst_fp2_inverse(blst_fp2 *,const blst_fp2 *);
void __wrap_blst_fp2_inverse(blst_fp2 *o,const blst_fp2 *a)
{ ++fp2_inverses;__real_blst_fp2_inverse(o,a); }
#define WIDE_WRAPPER(w,index) \
int __real_r52_miller_##w(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t); \
int __wrap_r52_miller_##w(r52_fp12 *o,const blst_p2_affine *q,const blst_p1_affine *p,size_t n) \
{ ++wide_calls[index];return __real_r52_miller_##w(o,q,p,n); }
WIDE_WRAPPER(2,0)
WIDE_WRAPPER(4,1)
WIDE_WRAPPER(8,2)
void __wrap_miller_loop_mav_scheduled_vec(vec384fp12 o,const POINTonE23_affine *q,const POINTonE13_affine *p,size_t n)
{ (void)o;(void)q;(void)p;(void)n;REQUIRE(!"production adapter entered R48 Miller"); }
/* Measured grouping (paper revision; experiments/miller-schedule.json), stated as rules independently of the
 * plan table in src/pairing_r52_schedule.c. wide[0..2] count 2/4/8-way calls. */
static void tail_block(unsigned narrow[4],unsigned wide[3],size_t r)
{ if (r>=1 && r<=3) ++narrow[r];else if (r==4) ++wide[0]; }
static void expected_schedule_zen5(unsigned narrow[4],unsigned wide[3],size_t n)
{
    if (!n) return;
    if (n<=3) { ++narrow[n];return; }
    if (n==6 || n==10) { ++wide[0];return; }
    if (n==5 || n==9 || n==13) { ++narrow[1];++wide[1];return; }
    if (n==14) { ++narrow[2];++wide[1];return; }
    if (n<=16) { ++wide[1];return; }
    if (n<=20) { size_t r=n-16; if (r<=3) ++narrow[r];else ++wide[1];++wide[1];return; }
    if (n%8>=1 && n%8<=3) ++narrow[n%8];
    if (n%8==4) ++wide[1];
    ++wide[2];
}
static void expected_schedule(unsigned narrow[4],unsigned wide[3],size_t n)
{
    if (avxpos4_host_profile()==AVXPOS4_HOST_ZEN5) { expected_schedule_zen5(narrow,wide,n);return; }
    if (!n) return;
    if (n<=3) { ++narrow[n];return; }
    if (n==4 || n==6 || n==10 || n==14) { ++wide[0];return; }
    if (n==5 || n==7) { ++narrow[1];++wide[0];return; }
    if (n==9 || n==13) { ++narrow[1];++wide[1];return; }
    if (n<=16) { ++wide[1];return; }
    if (n<=20) { tail_block(narrow,wide,n-16);++wide[1];return; }
    if (n%8>=1 && n%8<=4) tail_block(narrow,wide,n%8);
    ++wide[2];
}
static mpz_t prime;
static uint64_t random64(void) { state^=state<<13;state^=state>>7;state^=state<<17;return state; }
static blst_fp *coef(blst_fp12 *a,unsigned i) { return &a->fp6[i/6].fp2[(i%6)/2].fp[i%2]; }
static void random_fp12(blst_fp12 *out,unsigned pattern)
{
    mpz_t x;mpz_init(x);
    for (unsigned c=0;c<12;++c) {
        uint64_t words[6];for (unsigned k=0;k<6;++k) words[k]=random64();
        mpz_import(x,6,-1,8,0,0,words);mpz_mod(x,x,prime);
        if (pattern==0) mpz_set_ui(x,0);
        else if (pattern==1) mpz_sub_ui(x,prime,1+c%3);
        else if (pattern==2) { mpz_set_ui(x,1);mpz_mul_2exp(x,x,(50*c)%381);mpz_mod(x,x,prime); }
        memset(words,0,sizeof(words));size_t count=0;mpz_export(words,&count,-1,8,0,0,x);
        blst_fp_from_uint64(coef(out,c),words);
    }
    mpz_clear(x);
}
static void canonical(const blst_fp12 *a)
{
    for (unsigned i=0;i<12;++i) {
        mpz_t x;mpz_init(x);const blst_fp *f=&a->fp6[i/6].fp2[(i%6)/2].fp[i%2];
        mpz_import(x,6,-1,8,0,0,f->l);REQUIRE(mpz_cmp(x,prime)<0);mpz_clear(x);
    }
}
static void same(const blst_fp12 *a,const blst_fp12 *b)
{
    canonical(a);
    if (!blst_fp12_is_equal(a,b)) {
        fprintf(stderr,"comparison %u\n",checks);
        for (unsigned i=0;i<12;++i) {
            uint8_t x[48],y[48];
            blst_bendian_from_fp(x,&a->fp6[i/6].fp2[(i%6)/2].fp[i%2]);
            blst_bendian_from_fp(y,&b->fp6[i/6].fp2[(i%6)/2].fp[i%2]);
            if (memcmp(x,y,48)) {
                fprintf(stderr,"coefficient %u got ",i);for (unsigned j=0;j<48;++j) fprintf(stderr,"%02x",x[j]);
                fprintf(stderr,"\nexpected ");for (unsigned j=0;j<48;++j) fprintf(stderr,"%02x",y[j]);
                fputc('\n',stderr);
            }
        }
        REQUIRE(0);
    }
    ++checks;
}
static void *init_thread(void *unused)
{ (void)unused;blst_fp12 out; return (void *)(intptr_t)avxpos4_miller_loop_n(&out,NULL,NULL,0); }

static void arithmetic(void)
{
    for (unsigned i=0;i<128;++i) {
        blst_fp12 a,b,got,want,alias;
        random_fp12(&a,i<3?i:3);random_fp12(&b,i<3?2-i:3);
        REQUIRE(avxpos4_fp12_mul(&got,&a,blst_fp12_one())==0);same(&got,&a);
        blst_fp12_mul(&want,&a,&b);REQUIRE(avxpos4_fp12_mul(&got,&a,&b)==0);same(&got,&want);
        alias=a;REQUIRE(avxpos4_fp12_mul(&alias,&alias,&b)==0);same(&alias,&want);
        alias=b;REQUIRE(avxpos4_fp12_mul(&alias,&a,&alias)==0);same(&alias,&want);
        if (i<16) {
            unsigned s0=scalar_cyclo,c0=packed_cyclo,v0=fp2_inverses;
            blst_final_exp(&want,&a);REQUIRE(avxpos4_final_exp(&got,&a)==0);same(&got,&want);
            REQUIRE(scalar_cyclo==s0&&packed_cyclo-c0==10&&packed_cyclo_runs==0&&fp2_inverses-v0==1);
            alias=a;REQUIRE(avxpos4_final_exp(&alias,&alias)==0);same(&alias,&want);
        }
    }
}
static void make_points(blst_p1_affine p[129],blst_p2_affine q[129])
{
    for (unsigned i=0;i<129;++i) {
        uint8_t scalar[32];for (unsigned j=0;j<32;++j) scalar[j]=(uint8_t)random64();
        scalar[31]&=0x3f;
        blst_p1 pp;blst_p2 qq;blst_p1_mult(&pp,blst_p1_generator(),scalar,254);
        scalar[0]^=0x56;blst_p2_mult(&qq,blst_p2_generator(),scalar,254);
        blst_p1_to_affine(p+i,&pp);blst_p2_to_affine(q+i,&qq);
    }
}
static void check_miller(const blst_p1_affine *p,const blst_p2_affine *q,size_t n)
{
    blst_fp12 shared,reference=*blst_fp12_one(),got,want,term;
    unsigned calls[4],wide[3];memcpy(calls,narrow_calls,sizeof(calls));memcpy(wide,wide_calls,sizeof(wide));size_t finite=0;
    for (size_t i=0;i<n;++i) if (!blst_p1_affine_is_inf(p+i)&&!blst_p2_affine_is_inf(q+i)) ++finite;
    for (size_t i=0;i<finite/64;++i) expected_schedule(calls,wide,64);
    expected_schedule(calls,wide,finite%64);
    unsigned before_muls=blst_muls;
    REQUIRE(avxpos4_miller_loop_n(&shared,q,p,n)==0);
    /* Block products (>64 terms) are combined natively in R416, as R48 did
     * in-vector; no BLST Fp12 multiplication on the Miller path. */
    REQUIRE(blst_muls==before_muls);
    for (size_t k=0;k<4;++k) REQUIRE(narrow_calls[k]==calls[k]);
    for (size_t k=0;k<3;++k) REQUIRE(wide_calls[k]==wide[k]);
    for (size_t i=0;i<n;++i) if (!blst_p1_affine_is_inf(p+i)&&!blst_p2_affine_is_inf(q+i)) {
        blst_miller_loop(&term,q+i,p+i);blst_fp12_mul(&reference,&reference,&term);
    }
    blst_final_exp(&want,&reference);REQUIRE(avxpos4_final_exp(&got,&shared)==0);same(&got,&want);
    REQUIRE(avxpos4_fp12_finalverify(&shared,&reference));
    ++checks;
}
static void miller(void)
{
    blst_p1_affine p[129],original_p[129];blst_p2_affine q[129],original_q[129];
    make_points(p,q);memcpy(original_p,p,sizeof(p));memcpy(original_q,q,sizeof(q));
    const size_t ns[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,24,31,32,63,64,65,127,128,129};
    for (size_t i=0;i<sizeof(ns)/sizeof(ns[0]);++i) check_miller(p,q,ns[i]);
    REQUIRE(memcmp(p,original_p,sizeof(p))==0&&memcmp(q,original_q,sizeof(q))==0);
    for (unsigned i=0;i<8;++i) {
        memset(p+i,0,sizeof(*p));check_miller(p,q,8);
        p[i]=original_p[i];memset(q+i,0,sizeof(*q));check_miller(p,q,8);
        q[i]=original_q[i];
    }
    /* Filtering across a 64-term boundary must not drop or duplicate a term. */
    for (unsigned pos=0;pos<=64;pos+=64) {
        memset(p+pos,0,sizeof(*p));check_miller(p,q,65);p[pos]=original_p[pos];
        memset(q+pos,0,sizeof(*q));check_miller(p,q,65);q[pos]=original_q[pos];
    }
    /* A wide request may filter down to a narrow native block. */
    const size_t filtered_ns[]={4,64,65,129};
    for (unsigned i=0;i<sizeof(filtered_ns)/sizeof(filtered_ns[0]);++i) for (unsigned keep=1;keep<=3;++keep) {
        memset(p,0,sizeof(p));
        for (unsigned k=0;k<keep;++k) p[filtered_ns[i]-1-k]=original_p[filtered_ns[i]-1-k];
        check_miller(p,q,filtered_ns[i]);
    }
    memcpy(p,original_p,sizeof(p));
    for (size_t n=1;n<=3;++n) for (size_t pos=0;pos<n;++pos) {
        memset(p+pos,0,sizeof(*p));check_miller(p,q,n);p[pos]=original_p[pos];
        memset(q+pos,0,sizeof(*q));check_miller(p,q,n);q[pos]=original_q[pos];
    }
    memset(p,0,sizeof(p));check_miller(p,q,65);
    memcpy(p,original_p,sizeof(p));memset(q,0,sizeof(q));check_miller(p,q,9);
    memcpy(q,original_q,sizeof(q));p[1]=p[0];q[1]=q[0];
    blst_fp_cneg(&p[1].y,&p[1].y,1);check_miller(p,q,2);
    blst_fp12 shared,zero={0},mutated;
    REQUIRE(avxpos4_miller_loop_n(&shared,q,p,2)==0);
    REQUIRE(avxpos4_fp12_finalverify(&shared,blst_fp12_one()));
    unsigned before=narrow_calls[2],before_final=final_calls;
    REQUIRE(avxpos4_pairing_product_is_one(q,p,2));
    REQUIRE(narrow_calls[2]==before+1&&final_calls==before_final+1);
    REQUIRE(!avxpos4_fp12_finalverify(&shared,&zero));
    REQUIRE(!avxpos4_fp12_finalverify(&zero,&zero));
    REQUIRE(avxpos4_miller_loop_n(&mutated,q,p,3)==0);
    REQUIRE(!avxpos4_fp12_finalverify(&shared,&mutated));
    REQUIRE(avxpos4_miller_loop_n(&shared,NULL,NULL,0)==0);same(&shared,blst_fp12_one());
    mutated=shared;REQUIRE(avxpos4_miller_loop_n(&shared,NULL,p,1)==-1);same(&shared,&mutated);
    REQUIRE(avxpos4_miller_loop_n(&shared,q,p,SIZE_MAX)==-1);same(&shared,&mutated);
    REQUIRE(avxpos4_final_exp(&shared,NULL)==-1);same(&shared,&mutated);
    REQUIRE(avxpos4_fp12_mul(&shared,NULL,&mutated)==-1);same(&shared,&mutated);
    REQUIRE(!avxpos4_fp12_finalverify(NULL,&mutated));
    const size_t page=(size_t)sysconf(_SC_PAGESIZE);
    void *pm=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    void *qm=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(pm!=MAP_FAILED&&qm!=MAP_FAILED);
    REQUIRE(mprotect((char*)pm+page,page,PROT_NONE)==0&&mprotect((char*)qm+page,page,PROT_NONE)==0);
    blst_p1_affine *pp=(blst_p1_affine*)((char*)pm+page-3*sizeof(*pp));
    blst_p2_affine *qq=(blst_p2_affine*)((char*)qm+page-3*sizeof(*qq));
    memcpy(pp,original_p,3*sizeof(*pp));memcpy(qq,original_q,3*sizeof(*qq));check_miller(pp,qq,3);
    munmap(pm,2*page);munmap(qm,2*page);
}
int main(void)
{
    __builtin_cpu_init();if (!__builtin_cpu_supports("avx512ifma")) return 77;
    mpz_init_set_str(prime,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);
    pthread_t threads[4];for (unsigned i=0;i<4;++i) REQUIRE(!pthread_create(threads+i,NULL,init_thread,NULL));
    for (unsigned i=0;i<4;++i) { void *result;REQUIRE(!pthread_join(threads[i],&result)&&result==NULL); }
    arithmetic();miller();mpz_clear(prime);
    REQUIRE(final_calls>0&&narrow_calls[1]>0&&narrow_calls[2]>0&&narrow_calls[3]>0);
    REQUIRE(wide_calls[0]>0&&wide_calls[1]>0&&wide_calls[2]>0);
    printf("PASS pairing adapter: %u comparisons; canonical boundaries, random/edge Fp12 mul and aliases, in-place final exp, n=0..17/24/31/32/63/64/65/127/128/129, independent scalar BLST oracle, exact 1/2/4/8 routing counters and R48-entry trap, final-exponent route counters (10 packed isolated squares, 1 BLST Fp2 inverse), infinity/cancellation/wrong pairing, guard pages, concurrent empty calls\n",checks);
    return 0;
}
