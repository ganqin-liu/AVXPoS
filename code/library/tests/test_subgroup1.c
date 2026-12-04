#define _GNU_SOURCE
#include "avxpos4_frontend1.h"
#include "avxpos4_subgroup1.h"
#include "../src/subgroup1_internal.h"
#include "point1_oracle.h"
#include "subgroup8_fixtures.h"
#include "batch_avx.h"
#include <sys/mman.h>
#include <unistd.h>

#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#c);exit(1); } } while (0)
static unsigned native_lanes,chain_lanes,psi_lanes,boundary_batches;
static uint8_t mask(const uint64_t *p,unsigned group)
{ return group==1?avxpos4_r52_g1_jac1_subgroup((const avxpos4_g1_jac1 *)p):avxpos4_r52_g2_jac1_subgroup((const avxpos4_g2_jac1 *)p); }
static void chain(uint64_t *out,const uint64_t *in,unsigned group)
{
    if (group==1) avxpos4_r52_g1_jac1_mul_abs_x((avxpos4_g1_jac1 *)out,(const avxpos4_g1_jac1 *)in);
    else avxpos4_r52_g2_jac1_mul_abs_x((avxpos4_g2_jac1 *)out,(const avxpos4_g2_jac1 *)in);
}
static uint64_t affine_check(const void *in,unsigned group)
{ return group==1?avxpos4_p1_affine_groupcheck1(in):avxpos4_p2_affine_groupcheck1(in); }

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

static void check_point(const p8_oracle *point,unsigned group,unsigned salt)
{
    const avxpos4_point1_kernel *k=avxpos4_point1_select(group,"jacobian","add");
    _Alignas(64) uint64_t memory[66],saved[64],out[64];uint64_t *in=memory+1;
    memory[0]=memory[k->words+1]=UINT64_C(0xabcdef034289);p1_pack(in,point,k,salt);
    size_t bytes=k->words*sizeof(uint64_t);memcpy(saved,in,bytes);
    int expected=sg8_slow_member(point,group);
    REQUIRE(expected==(group==1?blst_p1_in_g1(&point->p1):blst_p2_in_g2(&point->p2)));
    REQUIRE(mask(in,group)==expected && !memcmp(saved,in,bytes));++native_lanes;
    mpz_t x;mpz_init_set_str(x,"d201000000010000",16);p8_oracle reference,actual;
    sg8_slow_mul(&reference,point,group,x);mpz_clear(x);
    for (unsigned alias=0;alias<2;++alias) {
        if (alias) { memcpy(out,in,bytes);chain(out,out,group); } else chain(out,in,group);
        REQUIRE(p1_range(out,k) && p1_unpack(&actual,out,k) && p8_equal(&actual,&reference,group));++chain_lanes;
    }
    if (group==2) {
        avxpos4_r52_g2_jac1_psi((void *)out,(const void *)in);
        uint64_t same[64];memcpy(same,in,bytes);avxpos4_r52_g2_jac1_psi((void *)same,(const void *)same);
        blst_p2 want;oracle_psi(&want,&point->p2);
        REQUIRE(!memcmp(same,out,bytes) && p1_range(out,k) && p1_unpack(&actual,out,k));
        REQUIRE(blst_p2_is_equal(&actual.p2,&want) && blst_p2_on_curve(&actual.p2));++psi_lanes;
    }
    union { blst_p1_affine g1;blst_p2_affine g2; } affine,copy;
    size_t stride=group==1?sizeof(affine.g1):sizeof(affine.g2);
    if (group==1) blst_p1_to_affine(&affine.g1,&point->p1);else blst_p2_to_affine(&affine.g2,&point->p2);
    memcpy(&copy,&affine,stride);
    REQUIRE(affine_check(&affine,group)==(expected&&!p8_inf(point,group)));++boundary_batches;
    REQUIRE(!memcmp(&affine,&copy,stride) && !memcmp(saved,in,bytes));
    REQUIRE(memory[0]==UINT64_C(0xabcdef034289) && memory[k->words+1]==memory[0]);
}
static void guard(unsigned group)
{
    size_t page=(size_t)sysconf(_SC_PAGESIZE);
    uint8_t *memory=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(memory!=MAP_FAILED && !mprotect(memory+page,page,PROT_NONE));
    p8_oracle p;p8_seed(&p,group,6789,0);
    size_t stride=group==1?sizeof(blst_p1_affine):sizeof(blst_p2_affine);
    void *a=memory+page-stride;
    if (group==1) blst_p1_to_affine(a,&p.p1);else blst_p2_to_affine(a,&p.p2);
    REQUIRE(affine_check(a,group)==1 && !affine_check(NULL,group));++boundary_batches;
    const avxpos4_point1_kernel *k=avxpos4_point1_select(group,"jacobian","add");
    uint64_t *native=(uint64_t *)(void *)(memory+page-k->words*8);p1_pack(native,&p,k,0x10002);
    REQUIRE(mask(native,group)==1 && !munmap(memory,2*page));
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    REQUIRE(!avxpos4_r52_g1_jac1_subgroup(NULL) && !avxpos4_r52_g2_jac1_subgroup(NULL));
    for (unsigned group=1;group<=2;++group) {
        p8_oracle torsion[2];sg8_torsion(torsion,group,group==1?3:13);sg8_torsion(torsion+1,group,group==1?11:23);
        for (unsigned trial=0;trial<48;++trial) {
            p8_oracle p;p8_seed(&p,group,937218+809*trial,trial&1);
            switch (trial%8) {
            case 2:p=torsion[0];break;
            case 3:p=torsion[1];break;
            case 4:memset(&p,0,sizeof(p));break;
            case 5:p8_add(&p,&p,torsion+trial%2,group);break;
            case 6:p=torsion[0];p8_negate(&p,group);break;
            default:break;
            }
            check_point(&p,group,(trial&1?0x10000:0)+17+trial*19);
        }
        guard(group);
    }
    printf("PASS subgroup1: %u native predicates vs generic [r]/BLST, %u fixed-|x| with aliases, %u independent psi, %u strict affine; order 3/11/13/23, finite X=0, infinity, pure-imaginary Z, lazy 0/p and guards\n",native_lanes,chain_lanes,psi_lanes,boundary_batches);
    return 0;
}
