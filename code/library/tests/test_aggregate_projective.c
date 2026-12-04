#define _GNU_SOURCE
#include "avxpos4_verify.h"
#include "verify_fixtures.h"
#include "subgroup8_fixtures.h"
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
#define REQUIRE(c) do { if (!(c)) { fprintf(stderr,"FAIL aggregate projective %d: %s\n",__LINE__,#c);exit(1); } } while (0)
static unsigned checks,inverses;
static int fail_malloc;
void *__real_malloc(size_t);
void *__wrap_malloc(size_t n) { return fail_malloc?NULL:__real_malloc(n); }
void __real_blst_fp_inverse(blst_fp *,const blst_fp *);
void __wrap_blst_fp_inverse(blst_fp *out,const blst_fp *in) { ++inverses;__real_blst_fp_inverse(out,in); }
static void check(const blst_p1_affine *p,size_t n,unsigned workers)
{
    avxpos4_p1_accumulator *state[4]={0};blst_p1_affine want,got,again;
    verify_blst_sum(&want,p,n);inverses=0;
    for (unsigned i=0;i<workers;++i) {
        size_t start=n*i/workers,end=n*(i+1)/workers;
        state[i]=avxpos4_p1_accumulator_new(p+start,end-start);REQUIRE(state[i]);
    }
    for (unsigned stride=1;stride<workers;stride*=2)
        for (unsigned i=0;i+stride<workers;i+=2*stride) REQUIRE(avxpos4_p1_accumulator_merge(state[i],state[i+stride]));
    REQUIRE(inverses==0);
    REQUIRE(avxpos4_p1_accumulator_to_affine(&got,state[0]));
    REQUIRE(!memcmp(&got,&want,sizeof(got)) && inverses==!blst_p1_affine_is_inf(&want));
    REQUIRE(avxpos4_p1_accumulator_to_affine(&again,state[0]) && !memcmp(&got,&again,sizeof(got)));
    REQUIRE(avxpos4_p1_accumulator_merge(state[0],state[0]));
    blst_p1 doubled;blst_p1_from_affine(&doubled,&want);blst_p1_double(&doubled,&doubled);blst_p1_to_affine(&want,&doubled);
    REQUIRE(avxpos4_p1_accumulator_to_affine(&got,state[0]) && !memcmp(&got,&want,sizeof(got)));
    for (unsigned i=0;i<workers;++i) avxpos4_p1_accumulator_free(state[i]);
    ++checks;
}
int main(void)
{
    if (!avxpos4_cpu_supports_ifma()) return 77;
    verify_fixtures f;verify_make_fixtures(&f);blst_p1_affine p[520];
    const unsigned sizes[]={1,2,3,4,5,6,7,8,9,15,16,17,31,32,33,127,128,129,499,500,501,511,512,513};
    for (unsigned scenario=0;scenario<7;++scenario) for (unsigned ni=0;ni<sizeof(sizes)/sizeof(*sizes);++ni) {
        unsigned n=sizes[ni];memcpy(p,f.pk,n*sizeof(*p));
        for (unsigned i=0;i<n;++i) {
            if (scenario==1) p[i]=f.pk[0];
            if (scenario==2) memset(p+i,0,sizeof(*p));
            if (scenario==3) { p[i]=f.pk[i%8];if ((i/8)%2) blst_fp_cneg(&p[i].y,&p[i].y,1); }
            if (scenario==4) { p[i]=f.pk[i%(n/2?n/2:1)];if (i>=n/2) blst_fp_cneg(&p[i].y,&p[i].y,1); }
            if (scenario==5 && i%3) memset(p+i,0,sizeof(*p));
            if (scenario==6) { p8_oracle torsion;sg8_torsion(&torsion,1,i%2?3:11);blst_p1_to_affine(p+i,&torsion.p1); }
        }
        for (unsigned w=1;w<=4;++w) if (w<=n) check(p,n,w);
    }
    REQUIRE(!avxpos4_p1_accumulator_new(NULL,1));REQUIRE(!avxpos4_p1_accumulator_new(p,0));
    REQUIRE(!avxpos4_p1_accumulator_new(p,(size_t)PTRDIFF_MAX/sizeof(*p)+1));
    fail_malloc=1;REQUIRE(!avxpos4_p1_accumulator_new(p,8));fail_malloc=0;
    avxpos4_p1_accumulator *state=avxpos4_p1_accumulator_new(f.pk,8);REQUIRE(state);
    REQUIRE(!avxpos4_p1_accumulator_merge(NULL,state) && !avxpos4_p1_accumulator_merge(state,NULL));
    memset(p,0xa5,sizeof(*p));blst_p1_affine sentinel=p[0];
    REQUIRE(!avxpos4_p1_accumulator_to_affine(p,NULL) && !memcmp(p,&sentinel,sizeof(sentinel)));
    REQUIRE(!avxpos4_p1_accumulator_to_affine(NULL,state));avxpos4_p1_accumulator_free(state);avxpos4_p1_accumulator_free(NULL);
    size_t page=(size_t)sysconf(_SC_PAGESIZE);unsigned char *mem=mmap(NULL,2*page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    REQUIRE(mem!=MAP_FAILED && !mprotect(mem+page,page,PROT_NONE));
    for (unsigned n=1;n<=9;++n) { blst_p1_affine *end=(void *)(mem+page-n*sizeof(*end));memcpy(end,f.pk,n*sizeof(*end));check(end,n,1); }
    REQUIRE(!munmap(mem,2*page));
    printf("PASS projective aggregation: %u BLST/full-curve/cancellation/partition/alias/guard checks; sole final inverse and malloc failure\n",checks);
    return 0;
}
