#define _GNU_SOURCE
#include "../src/pairing_r52_internal.h"
#include "avxpos4_pairing.h"
#include "fp12_avx.h"
#include <gmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static unsigned checks,width_now,n_now;
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d: %s (width=%u n=%u check=%u)\n",__LINE__,#x,width_now,n_now,checks);exit(1); } } while (0)
static uint64_t rng=UINT64_C(0x52c3e8b1a907d64f);
static uint64_t random64(void) { rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng; }
static mpz_t prime,twop;
typedef int (*miller_fn)(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
static const struct { unsigned width,limit;miller_fn merged,lanes; } modes[]={
    {2,16,r52_miller_2,r52_miller_2_lanes},
    {4,16,r52_miller_4,r52_miller_4_lanes},
    {8,64,r52_miller_8,r52_miller_8_lanes},
};
static void bounds(const r52_fp12 *a)
{
    mpz_t x;mpz_init(x);
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j) for (unsigned c=0;c<2;++c) {
        mpz_set_ui(x,0);
        for (unsigned k=8;k--;) {
            uint64_t d=a->c[h].c[j].v[2*k+c];REQUIRE(d<(UINT64_C(1)<<52));
            mpz_mul_2exp(x,x,52);mpz_add_ui(x,x,d);
        }
        REQUIRE(mpz_cmp(x,twop)<0);
    }
    mpz_clear(x);
}
static void compare(const r52_fp12 *a,const blst_fp12 *raw_reference)
{
    bounds(a);blst_fp12 raw,got,want;r52_fp12_export(&raw,a);
    mpz_t x;mpz_init(x);
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j) for (unsigned c=0;c<2;++c) {
        mpz_import(x,6,-1,8,0,0,raw.fp6[h].fp2[j].fp[c].l);REQUIRE(mpz_cmp(x,prime)<0);
    }
    mpz_clear(x);blst_final_exp(&got,&raw);blst_final_exp(&want,raw_reference);
    REQUIRE(blst_fp12_is_equal(&got,&want));++checks;
}
static void compare_raw(const r52_fp12 *a,const blst_fp12 *want)
{
    bounds(a);blst_fp12 got;r52_fp12_export(&got,a);
    REQUIRE(blst_fp12_is_equal(&got,want));++checks;
}
static void arbitrary(r52_fp12 *a,unsigned serial)
{
    mpz_t x;mpz_init(x);
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j) for (unsigned c=0;c<2;++c) {
        uint64_t words[7];for (unsigned k=0;k<7;++k) words[k]=random64();
        switch ((serial+6*h+2*j+c)%11) {
        case 0: mpz_set_ui(x,0);break;
        case 1: mpz_set_ui(x,1);break;
        case 2: mpz_sub_ui(x,prime,1);break;
        case 3: mpz_set(x,prime);break;
        case 4: mpz_add_ui(x,prime,1);break;
        case 5: mpz_sub_ui(x,twop,1);break;
        default: mpz_import(x,7,-1,8,0,0,words);mpz_mod(x,x,twop);break;
        }
        for (unsigned k=0;k<8;++k) {
            a->c[h].c[j].v[2*k+c]=mpz_get_ui(x)&((UINT64_C(1)<<52)-1);
            mpz_fdiv_q_2exp(x,x,52);
        }
    }
    mpz_clear(x);
}
static void pair2_arithmetic(void)
{
    width_now=2;
    for (unsigned i=0;i<128;++i) {
        n_now=i;r52_fp12 in[2],got[2],alias[2],line_value[2];r52_fp6 line[2];
        blst_fp12 raw[2],want[2],raw_line[2];
        for (unsigned lane=0;lane<2;++lane) {
            r52_fp12 source;arbitrary(&in[lane],i+3*lane);arbitrary(&source,i+7*lane+5);
            if (i==0) memset(&in[lane],0,sizeof(in[lane]));
            if (i==1) r52_fp12_one(&in[lane]);
            line[lane]=source.c[0];
            if (i==2) memset(&line[lane],0,sizeof(line[lane]));
            memset(&line_value[lane],0,sizeof(line_value[lane]));
            line_value[lane].c[0].c[0]=line[lane].c[0];
            line_value[lane].c[0].c[1]=line[lane].c[1];
            line_value[lane].c[1].c[1]=line[lane].c[2];
            r52_fp12_export(&raw[lane],&in[lane]);r52_fp12_export(&raw_line[lane],&line_value[lane]);
            blst_fp12_sqr(&want[lane],&raw[lane]);
        }
        r52_fp12_pair2_sqr(got,in);memcpy(alias,in,sizeof(alias));r52_fp12_pair2_sqr(alias,alias);
        for (unsigned lane=0;lane<2;++lane) { compare_raw(&got[lane],&want[lane]);compare_raw(&alias[lane],&want[lane]); }
        r52_fp12_pair2_sparse(got,in,line);memcpy(alias,in,sizeof(alias));r52_fp12_pair2_sparse(alias,alias,line);
        for (unsigned lane=0;lane<2;++lane) {
            blst_fp12_mul(&want[lane],&raw[lane],&raw_line[lane]);
            compare_raw(&got[lane],&want[lane]);compare_raw(&alias[lane],&want[lane]);
        }
    }
}
static void points(blst_p1_affine p[64],blst_p2_affine q[64],blst_fp12 terms[64],unsigned pattern)
{
    for (unsigned i=0;i<64;++i) {
        byte scalar[32];for (unsigned j=0;j<32;++j) scalar[j]=(byte)random64();scalar[31]&=0x3f;
        blst_p1 pp;blst_p2 qq;blst_p1_mult(&pp,blst_p1_generator(),scalar,254);
        scalar[0]^=0x52;blst_p2_mult(&qq,blst_p2_generator(),scalar,254);
        blst_p1_to_affine(&p[i],&pp);blst_p2_to_affine(&q[i],&qq);
        if (pattern==1 && i) { p[i]=p[0];q[i]=q[0]; }
        if (pattern==2 && (i&1)) { p[i]=p[i-1];q[i]=q[i-1];blst_fp_cneg(&p[i].y,&p[i].y,1); }
        if (pattern==3 && i>=8) { p[i]=p[i%8];q[i]=q[i%8];if ((i/8)&1) blst_fp_cneg(&p[i].y,&p[i].y,1); }
        blst_miller_loop(&terms[i],&q[i],&p[i]);
    }
}
static blst_fp12 product(const blst_fp12 terms[64],size_t first,size_t step,size_t n)
{
    blst_fp12 out=*blst_fp12_one();
    for (size_t i=first;i<n;i+=step) blst_fp12_mul(&out,&out,&terms[i]);
    return out;
}
static void matrix(void)
{
    blst_p1_affine p[64];blst_p2_affine q[64];blst_fp12 terms[64];
    for (unsigned pattern=0;pattern<4;++pattern) {
        points(p,q,terms,pattern);
        for (unsigned m=0;m<3;++m) {
            unsigned w=modes[m].width;width_now=w;
            for (unsigned n=0;n<=modes[m].limit;++n) {
                n_now=n;r52_fp12 lane[8],merged,folded;
                REQUIRE(!modes[m].lanes(lane,n?q:NULL,n?p:NULL,n));
                REQUIRE(!modes[m].merged(&merged,n?q:NULL,n?p:NULL,n));
                if (w==2) {
                    r52_fp12 control[2],control_merged;blst_fp12 reference;
                    REQUIRE(!r52_miller_2_lanes_control(control,n?q:NULL,n?p:NULL,n));
                    REQUIRE(!r52_miller_2_control(&control_merged,n?q:NULL,n?p:NULL,n));
                    for (unsigned l=0;l<2;++l) {
                        r52_fp12_export(&reference,&control[l]);compare_raw(&lane[l],&reference);
                    }
                    r52_fp12_export(&reference,&control_merged);compare_raw(&merged,&reference);
                }
                r52_fp12_one(&folded);
                for (unsigned l=0;l<w;++l) {
                    blst_fp12 want=product(terms,l,w,n);compare(&lane[l],&want);
                    r52_fp12_mul(&folded,&folded,&lane[l]);
                    if (l>=n) {
                        /* A lane with no terms must be raw one, not just a
                         * value annihilated by the final exponent. */
                        blst_fp12 identity;r52_fp12_export(&identity,&lane[l]);REQUIRE(blst_fp12_is_one(&identity));++checks;
                    }
                }
                blst_fp12 want=product(terms,0,1,n);compare(&merged,&want);
                /* The butterfly must equal multiplying its own lane values
                 * exactly; unlike cross-algorithm Miller outputs these have
                 * the same source and coordinate convention. */
                blst_fp12 a,b;r52_fp12_export(&a,&merged);r52_fp12_export(&b,&folded);
                REQUIRE(blst_fp12_is_equal(&a,&b));++checks;
            }
        }
        width_now=0;
        for (unsigned n=0;n<=64;++n) {
            n_now=n;r52_fp12 got;blst_fp12 want=product(terms,0,1,n);
            REQUIRE(!r52_miller_scheduled(&got,n?q:NULL,n?p:NULL,n));compare(&got,&want);
            /* Separate read-only R48 control. Only compare after final exp. */
            POINTonE13_affine oldp[64];POINTonE23_affine oldq[64];vec384fp12 raw;blst_fp12 old;
            memcpy(oldp,p,n*sizeof(*p));memcpy(oldq,q,n*sizeof(*q));
            miller_loop_mav_scheduled_vec(raw,oldq,oldp,n);memcpy(&old,raw,sizeof(old));compare(&got,&old);
        }
        /* Different legal group partitions must preserve the same product. */
        const size_t sizes[]={17,31,32,63,64},steps[]={1,2,3,4,5,6,7,8,9,13,16,31};
        for (unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);++i) for (unsigned j=0;j<sizeof(steps)/sizeof(steps[0]);++j) {
            size_t n=sizes[i];n_now=(unsigned)n;r52_fp12 total,part;r52_fp12_one(&total);
            for (size_t base=0;base<n;base+=steps[j]) {
                size_t count=n-base;if (count>steps[j]) count=steps[j];
                REQUIRE(!r52_miller_scheduled(&part,q+base,p+base,count));r52_fp12_mul(&total,&total,&part);
            }
            blst_fp12 want=product(terms,0,1,n);compare(&total,&want);
        }
    }
}
typedef struct { void *mapping,*data;size_t bytes; } guarded;
static guarded guard(size_t size)
{
    size_t page=(size_t)sysconf(_SC_PAGESIZE),middle=(size+page-1)/page*page;
    guarded g={.bytes=middle+2*page};
    g.mapping=mmap(NULL,g.bytes,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);REQUIRE(g.mapping!=MAP_FAILED);
    REQUIRE(!mprotect((char*)g.mapping+page,middle,PROT_READ|PROT_WRITE));
    g.data=(char*)g.mapping+page+middle-size;return g;
}
static void guards_and_errors(void)
{
    blst_p1_affine p[64];blst_p2_affine q[64];blst_fp12 terms[64];points(p,q,terms,0);
    for (unsigned m=0;m<3;++m) {
        unsigned w=modes[m].width,limit=modes[m].limit;width_now=w;
        const unsigned sizes[]={1,w-1,w,w+1,2*w-1,limit-1,limit};
        for (unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);++i) {
            unsigned n=sizes[i];n_now=n;guarded gp=guard(n*sizeof(*p)),gq=guard(n*sizeof(*q)),go=guard(w*sizeof(r52_fp12));
            memcpy(gp.data,p,n*sizeof(*p));memcpy(gq.data,q,n*sizeof(*q));
            REQUIRE(!modes[m].lanes(go.data,gq.data,gp.data,n));
            for (unsigned l=0;l<w;++l) { blst_fp12 want=product(terms,l,w,n);compare((r52_fp12*)go.data+l,&want); }
            REQUIRE(!modes[m].merged(go.data,gq.data,gp.data,n));
            blst_fp12 want=product(terms,0,1,n);compare(go.data,&want);
            REQUIRE(!memcmp(gp.data,p,n*sizeof(*p))&&!memcmp(gq.data,q,n*sizeof(*q)));
            REQUIRE(!munmap(gp.mapping,gp.bytes)&&!munmap(gq.mapping,gq.bytes)&&!munmap(go.mapping,go.bytes));
        }
        r52_fp12 out[8],before[8];memset(out,0xa5,sizeof(out));memcpy(before,out,sizeof(out));
        miller_fn fns[]={modes[m].merged,modes[m].lanes,r52_miller_2_control,r52_miller_2_lanes_control};
        for (unsigned j=0;j<(w==2?4u:2u);++j) {
            REQUIRE(fns[j](out,q,p,limit+1)==-1&&!memcmp(out,before,sizeof(out)));
            REQUIRE(fns[j](out,NULL,p,1)==-1&&!memcmp(out,before,sizeof(out)));
            REQUIRE(fns[j](out,q,NULL,1)==-1&&!memcmp(out,before,sizeof(out)));
            REQUIRE(fns[j](out,q,p,SIZE_MAX)==-1&&!memcmp(out,before,sizeof(out)));
            REQUIRE(fns[j](NULL,q,p,1)==-1);
        }
    }
    r52_fp12 out,before;memset(&out,0xa5,sizeof(out));before=out;
    REQUIRE(r52_miller_scheduled(&out,q,p,65)==-1&&!memcmp(&out,&before,sizeof(out)));
    REQUIRE(r52_miller_scheduled(&out,NULL,p,1)==-1&&!memcmp(&out,&before,sizeof(out)));
    REQUIRE(r52_miller_scheduled(&out,q,NULL,1)==-1&&!memcmp(&out,&before,sizeof(out)));
    REQUIRE(r52_miller_scheduled(NULL,q,p,1)==-1);
}
int main(void)
{
    __builtin_cpu_init();if (!__builtin_cpu_supports("avx512ifma")) return 77;
    mpz_init_set_str(prime,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);
    mpz_init(twop);mpz_mul_ui(twop,prime,2);pair2_arithmetic();matrix();guards_and_errors();mpz_clears(prime,twop,NULL);
    printf("PASS R52 wide Miller: %u comparisons; pair2 coefficient square/sparse vs BLST on lazy/boundary inputs with aliases, exact generic pair2 control before final exponent, every n through 16 (2x/4x) and 64 (8x), four point patterns, lane-specific BLST oracle, exact lane-product reduction, inactive-lane identity, R48 control, regrouping, normalized/canonical bounds, guard pages and failure output preservation\n",checks);
    return 0;
}
