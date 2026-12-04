#define _GNU_SOURCE
#include "avxpos4_frontend4.h"
#include "avxpos4_subgroup4.h"
#include "../src/subgroup4_internal.h"
#include "point4_oracle.h"
#include "subgroup8_fixtures.h"
#include "batch_avx.h"
#include <sys/mman.h>
#include <unistd.h>

#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#c);exit(1); } } while (0)
static unsigned native_lanes,chain_lanes,psi_lanes,boundary_batches,legacy_mismatches;
static uint8_t mask(const uint64_t *p,unsigned group)
{ return group==1?avxpos4_r52_g1_jac4_subgroup((const avxpos4_g1_jac4 *)p):avxpos4_r52_g2_jac4_subgroup((const avxpos4_g2_jac4 *)p); }
static void chain(uint64_t *out,const uint64_t *in,unsigned group)
{
    if (group==1) avxpos4_r52_g1_jac4_mul_abs_x((avxpos4_g1_jac4 *)out,(const avxpos4_g1_jac4 *)in);
    else avxpos4_r52_g2_jac4_mul_abs_x((avxpos4_g2_jac4 *)out,(const avxpos4_g2_jac4 *)in);
}
static uint64_t affine_check(const void *in,unsigned group,size_t n)
{ return group==1?avxpos4_p1_affines_groupcheck_batch4(in,n):avxpos4_p2_affines_groupcheck_batch4(in,n); }

static void fp2_power(blst_fp2 *out,const blst_fp2 *in,const mpz_t exponent)
{
    blst_fp2 result={0};p8_small(&result.fp[0],1);
    for (size_t bit=mpz_sizeinbase(exponent,2);bit--;) {
        blst_fp2_sqr(&result,&result);
        if (mpz_tstbit(exponent,bit)) blst_fp2_mul(&result,&result,in);
    }
    *out=result;
}
static void oracle_psi(blst_p2 *out,const blst_p2 *in)
{
    static int ready;static blst_fp2 cx,cy;
    if (!ready) {
        blst_fp2 xi;p8_small(&xi.fp[0],1);p8_small(&xi.fp[1],1);blst_fp2_inverse(&xi,&xi);
        mpz_t p,e;mpz_init_set_str(p,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);mpz_init(e);
        mpz_sub_ui(p,p,1);mpz_divexact_ui(e,p,3);fp2_power(&cx,&xi,e);
        mpz_divexact_ui(e,p,2);fp2_power(&cy,&xi,e);mpz_clears(p,e,NULL);ready=1;
    }
    blst_p2 result=*in;
    blst_fp_cneg(&result.x.fp[1],&result.x.fp[1],1);
    blst_fp_cneg(&result.y.fp[1],&result.y.fp[1],1);
    blst_fp_cneg(&result.z.fp[1],&result.z.fp[1],1);
    blst_fp2_mul(&result.x,&result.x,&cx);blst_fp2_mul(&result.y,&result.y,&cy);*out=result;
}

static void check_batch(const p8_oracle points[4],unsigned group,unsigned salt)
{
    const avxpos4_point4_kernel *k=avxpos4_point4_select(group,"jacobian","add");
    _Alignas(64) uint64_t memory[194],saved[192],out[192];uint64_t *in=memory+1;
    p4_pack(in,points,k,salt);size_t bytes=k->words*sizeof(uint64_t);memcpy(saved,in,bytes);
    uint8_t expected=0;
    for (unsigned lane=0;lane<4;++lane) {
        int member=sg8_slow_member(points+lane,group);
        REQUIRE(member==(group==1?blst_p1_in_g1(&points[lane].p1):blst_p2_in_g2(&points[lane].p2)));
        if (member) expected|=(uint8_t)(1u<<lane);
    }
    REQUIRE(mask(in,group)==expected && !memcmp(saved,in,bytes));native_lanes+=4;
    mpz_t x;mpz_init_set_str(x,"d201000000010000",16);
    for (unsigned alias=0;alias<2;++alias) {
        if (alias) { memcpy(out,in,bytes);chain(out,out,group); } else chain(out,in,group);
        REQUIRE(p4_range(out,k));p8_oracle actual[4];REQUIRE(p4_unpack(actual,out,k));
        for (unsigned lane=0;lane<4;++lane) {
            p8_oracle reference;sg8_slow_mul(&reference,points+lane,group,x);
            REQUIRE(p8_equal(actual+lane,&reference,group));++chain_lanes;
        }
    }
    mpz_clear(x);REQUIRE(!memcmp(saved,in,bytes));
    if (group==2) {
        /* Scalar BLST field operations derive psi independently, including
         * non-subgroup points and projective scales with purely imaginary Z. */
        avxpos4_r52_g2_jac4_psi((avxpos4_g2_jac4 *)out,(const avxpos4_g2_jac4 *)in);
        uint64_t same[192];memcpy(same,in,bytes);
        avxpos4_r52_g2_jac4_psi((avxpos4_g2_jac4 *)same,(const avxpos4_g2_jac4 *)same);
        REQUIRE(!memcmp(same,out,bytes) && p4_range(out,k));
        p8_oracle actual[4];REQUIRE(p4_unpack(actual,out,k));
        for (unsigned lane=0;lane<4;++lane) {
            blst_p2 expected_psi;oracle_psi(&expected_psi,&points[lane].p2);
            REQUIRE(blst_p2_on_curve(&actual[lane].p2) && blst_p2_is_equal(&actual[lane].p2,&expected_psi));++psi_lanes;
        }
    }
    union { blst_p1_affine g1[4];blst_p2_affine g2[4]; } affine,copy;
    size_t stride=group==1?sizeof(blst_p1_affine):sizeof(blst_p2_affine);uint8_t valid=expected;
    for (unsigned lane=0;lane<4;++lane) {
        if (group==1) blst_p1_to_affine(&affine.g1[lane],&points[lane].p1);
        else blst_p2_to_affine(&affine.g2[lane],&points[lane].p2);
        if (p8_inf(points+lane,group)) valid&=(uint8_t)~(1u<<lane);
    }
    memcpy(&copy,&affine,4*stride);
    for (size_t n=1;n<=4;++n) {
        unsigned wanted=(1u<<n)-1;REQUIRE(affine_check(&affine,group,n)==((valid&wanted)==wanted));++boundary_batches;
    }
    REQUIRE(!memcmp(&affine,&copy,4*stride));
    uint8_t legacy[4];uint64_t all;
    if (group==1) { blst_p1 jac[4];for (unsigned i=0;i<4;++i) blst_p1_from_affine(jac+i,affine.g1+i);all=groupcheck_g1_4x(jac,legacy); }
    else { blst_p2 jac[4];for (unsigned i=0;i<4;++i) blst_p2_from_affine(jac+i,affine.g2+i);all=groupcheck_g2_4x(jac,legacy); }
    if (all!=(uint64_t)(valid==15)) {
        fprintf(stderr,"legacy subgroup4 mismatch group=%u salt=%u old=%lu expected_mask=%u\n",group,salt,(unsigned long)all,valid);
        ++legacy_mismatches;
    }
    if (valid==15) REQUIRE(all==1);
}

static void guard(unsigned group)
{
    size_t page=(size_t)sysconf(_SC_PAGESIZE);
    uint8_t *memory=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(memory!=MAP_FAILED && !mprotect(memory+page,page,PROT_NONE));
    union { blst_p1_affine g1;blst_p2_affine g2; } point;
    size_t stride=group==1?sizeof(point.g1):sizeof(point.g2);
    if (group==1) blst_p1_to_affine(&point.g1,blst_p1_generator());else blst_p2_to_affine(&point.g2,blst_p2_generator());
    for (size_t n=1;n<=4;++n) {
        uint8_t *p=memory+page-n*stride;for (unsigned i=0;i<n;++i) memcpy(p+i*stride,&point,stride);
        REQUIRE(affine_check(p,group,n)==1);++boundary_batches;
    }
    REQUIRE(!affine_check(NULL,group,4) && !affine_check(memory+page,group,0) && !affine_check(memory+page,group,5));
    const avxpos4_point4_kernel *k=avxpos4_point4_select(group,"jacobian","add");
    p8_oracle points[4];for (unsigned i=0;i<4;++i) p8_seed(points+i,group,5671+i,0);
    uint64_t *native=(uint64_t *)(void *)(memory+page-k->words*sizeof(uint64_t));p4_pack(native,points,k,0x10002);
    REQUIRE(mask(native,group)==15);REQUIRE(!munmap(memory,2*page));
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    REQUIRE(!avxpos4_r52_g1_jac4_subgroup(NULL) && !avxpos4_r52_g2_jac4_subgroup(NULL));
    for (unsigned group=1;group<=2;++group) {
        p8_oracle torsion[2];sg8_torsion(torsion,group,group==1?3:13);sg8_torsion(torsion+1,group,group==1?11:13);
        for (unsigned batch=0;batch<32;++batch) {
            p8_oracle points[4];
            for (unsigned lane=0;lane<4;++lane) {
                p8_seed(points+lane,group,93827+batch*809+lane*53,batch&1);
                switch (batch%8) {
                case 2: if (lane==batch/8) points[lane]=torsion[0];break;
                case 3: if (lane&1) points[lane]=torsion[1];break;
                case 4: if (lane==batch/8) memset(points+lane,0,sizeof(*points));break;
                case 5: if (lane<2) points[lane]=torsion[lane];else p8_add(points+lane,points+lane,torsion+lane%2,group);break;
                case 6: memset(points+lane,0,sizeof(*points));break;
                default:break;
                }
            }
            check_batch(points,group,(batch&1?0x10000:0)+17+batch*19);
        }
        for (unsigned lane=0;lane<4;++lane) {
            p8_oracle points[4];for (unsigned i=0;i<4;++i) p8_seed(points+i,group,1923+i,0);
            points[lane]=torsion[lane%2];check_batch(points,group,723+lane);
        }
        guard(group);
    }
    printf("PASS subgroup4: %u native mask lanes vs generic [r]/BLST, %u fixed-|x| lanes incl aliases, %u psi lanes, %u affine n=1..4 batches; torsion 3/11/13, infinity, pure-imaginary G2 Z, lazy 0/p, guards; legacy mismatches=%u\n",native_lanes,chain_lanes,psi_lanes,boundary_batches,legacy_mismatches);
    return 0;
}
