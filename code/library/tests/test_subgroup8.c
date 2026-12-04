#define _GNU_SOURCE
#include "avxpos4_subgroup8.h"
#include "avxpos4_vms8.h"
#include "../src/subgroup8_internal.h"
#include "subgroup8_fixtures.h"
#include "artifact_point8_oracle.h"
#include "batch_avx.h"
#include <sys/mman.h>
#include <unistd.h>

extern uint64_t p1_affines_groupcheck_batch8_vec(const blst_p1_affine *,size_t);
extern uint64_t p2_affines_groupcheck_batch8_vec(const blst_p2_affine *,size_t);

#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c);exit(1); } } while (0)
static unsigned native_lanes,chain_lanes,boundary_batches;

static uint8_t native_mask(const uint64_t *p,unsigned group)
{ return group==1?avxpos4_r52_g1_jac8_subgroup((const avxpos4_g1_jac8 *)p):avxpos4_r52_g2_jac8_subgroup((const avxpos4_g2_jac8 *)p); }
static void native_mul(uint64_t *out,const uint64_t *in,unsigned group)
{
    if (group==1) avxpos4_r52_g1_jac8_mul_abs_x((avxpos4_g1_jac8 *)out,(const avxpos4_g1_jac8 *)in);
    else avxpos4_r52_g2_jac8_mul_abs_x((avxpos4_g2_jac8 *)out,(const avxpos4_g2_jac8 *)in);
}
static uint64_t affine_check(const void *in,unsigned group,size_t n)
{ return group==1?avxpos4_p1_affines_groupcheck_batch8(in,n):avxpos4_p2_affines_groupcheck_batch8(in,n); }

static void check_batch(const p8_oracle points[8],unsigned group,unsigned salt)
{
    _Alignas(64) uint64_t memory[384+8],saved[384],out[384];
    uint64_t *packed=memory+1; /* uint64_t alignment, deliberately not 64. */
    j8_pack(packed,points,group,52,salt);size_t bytes=192*group*sizeof(uint64_t);
    memcpy(saved,packed,bytes);REQUIRE(p8_range(packed,52,192*group));
    uint8_t expected=0;
    for (unsigned lane=0;lane<8;++lane) {
        int member=sg8_slow_member(points+lane,group);
        int blst=group==1?blst_p1_in_g1(&points[lane].p1):blst_p2_in_g2(&points[lane].p2);
        REQUIRE(member==blst);if (member) expected|=(uint8_t)(1u<<lane);
    }
    REQUIRE(native_mask(packed,group)==expected);REQUIRE(memcmp(saved,packed,bytes)==0);native_lanes+=8;
    p8_oracle scaled[8];REQUIRE(j8_unpack(scaled,packed,group,52));
    if (group==1) {
        pointe1_8x old;a48_pack((uint64_t *)&old,scaled,1);
        REQUIRE(subgroup_test_g1_pointe1_v8x(&old)==expected);
    } else {
        pointe2_8x old;a48_pack((uint64_t *)&old,scaled,2);
        REQUIRE(subgroup_test_g2_pointe2_v8x(&old)==expected);
    }
    mpz_t absx;mpz_init_set_str(absx,"d201000000010000",16);
    for (unsigned alias=0;alias<2;++alias) {
        if (alias) { memcpy(out,packed,bytes);native_mul(out,out,group); }
        else native_mul(out,packed,group);
        REQUIRE(p8_range(out,52,192*group));
        p8_oracle actual[8];REQUIRE(j8_unpack(actual,out,group,52));
        for (unsigned lane=0;lane<8;++lane) {
            p8_oracle reference;sg8_slow_mul(&reference,points+lane,group,absx);
            REQUIRE(p8_equal(actual+lane,&reference,group));++chain_lanes;
        }
    }
    mpz_clear(absx);REQUIRE(memcmp(saved,packed,bytes)==0);
    union { blst_p1_affine g1[8];blst_p2_affine g2[8]; } affine,copy;
    size_t stride=group==1?sizeof(blst_p1_affine):sizeof(blst_p2_affine);
    for (unsigned lane=0;lane<8;++lane) {
        if (group==1) blst_p1_to_affine(&affine.g1[lane],&points[lane].p1);
        else blst_p2_to_affine(&affine.g2[lane],&points[lane].p2);
    }
    memcpy(&copy,&affine,8*stride);
    uint8_t valid=expected;
    for (unsigned lane=0;lane<8;++lane) if (p8_inf(points+lane,group)) valid&=(uint8_t)~(1u<<lane);
    for (size_t n=1;n<=8;++n) {
        unsigned wanted=(1u<<n)-1;
        REQUIRE(affine_check(&affine,group,n)==((valid&wanted)==wanted));++boundary_batches;
    }
    REQUIRE(memcmp(&copy,&affine,8*stride)==0);
    uint64_t old=group==1?p1_affines_groupcheck_batch8_vec(affine.g1,8):p2_affines_groupcheck_batch8_vec(affine.g2,8);
    REQUIRE(old==(valid==0xff));
}

static void check_boundary_reads(unsigned group)
{
    long pagesize=sysconf(_SC_PAGESIZE);REQUIRE(pagesize>0);
    unsigned char *region=mmap(NULL,2*(size_t)pagesize,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(region!=MAP_FAILED);REQUIRE(mprotect(region+pagesize,(size_t)pagesize,PROT_NONE)==0);
    union { blst_p1_affine g1;blst_p2_affine g2; } point;
    size_t stride=group==1?sizeof(point.g1):sizeof(point.g2);
    if (group==1) blst_p1_to_affine(&point.g1,blst_p1_generator());
    else blst_p2_to_affine(&point.g2,blst_p2_generator());
    for (size_t n=1;n<=8;++n) {
        unsigned char *in=region+pagesize-n*stride;
        for (size_t i=0;i<n;++i) memcpy(in+i*stride,&point,stride);
        REQUIRE(affine_check(in,group,n)==1);++boundary_batches;
    }
    REQUIRE(affine_check(NULL,group,8)==0);
    REQUIRE(affine_check(region+pagesize,group,0)==0);
    REQUIRE(affine_check(region+pagesize,group,9)==0);
    REQUIRE(munmap(region,2*(size_t)pagesize)==0);
}

int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    REQUIRE(avxpos4_r52_g1_jac8_subgroup(NULL)==0 && avxpos4_r52_g2_jac8_subgroup(NULL)==0);
    for (unsigned group=1;group<=2;++group) {
        p8_oracle torsion[2];
        sg8_torsion(&torsion[0],group,group==1?3:13);
        sg8_torsion(&torsion[1],group,group==1?11:13);
        REQUIRE(p8_on_curve(torsion,group)&&p8_on_curve(torsion+1,group));
        REQUIRE(!sg8_slow_member(torsion,group)&&!sg8_slow_member(torsion+1,group));
        for (unsigned batch=0;batch<32;++batch) {
            p8_oracle points[8];
            for (unsigned lane=0;lane<8;++lane) {
                p8_seed(points+lane,group,UINT64_C(93827)+batch*809+lane*53,(batch&1)!=0);
                switch (batch%8) {
                case 2: if (lane==batch/8) points[lane]=torsion[0];break;
                case 3: if (lane&1) points[lane]=torsion[lane%2];break;
                case 4: if (lane==batch/8) memset(points+lane,0,sizeof(*points));break;
                case 5:
                    if (lane<4) { points[lane]=torsion[lane%2];if (lane&2) p8_negate(points+lane,group); }
                    else p8_add(points+lane,points+lane,torsion+lane%2,group);
                    break;
                case 6: memset(points+lane,0,sizeof(*points));break;
                default: break;
                }
            }
            check_batch(points,group,17+batch*19);
        }
        /* Move a failing point through every mask bit, with other lanes valid. */
        for (unsigned lane=0;lane<8;++lane) {
            p8_oracle points[8];
            for (unsigned j=0;j<8;++j) p8_seed(points+j,group,1923+j,0);
            points[lane]=torsion[lane%2];check_batch(points,group,723+lane);
        }
        check_boundary_reads(group);
    }
    printf("PASS subgroup8: %u native lane masks vs generic [r] ladder, BLST and R48; %u fixed-|x| lane outputs incl exact aliases; %u affine batches n=1..8; G1 order-3/11, G2 order-13, scaled/redundant/infinity, input preservation and guard pages\n",native_lanes,chain_lanes,boundary_batches);
    return 0;
}
