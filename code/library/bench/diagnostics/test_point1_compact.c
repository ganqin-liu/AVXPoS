/* Full-curve point checks plus direct GMP checks of the range reducer. */
#define main point1_compact_point_tests
#define avxpos4_point1_kernels avxpos4_trial_point1_kernels
#define avxpos4_point1_kernel_count avxpos4_trial_point1_kernel_count
#include "../../tests/test_point1.c"
#undef main
extern void avxpos4_trial_compact_shrink(uint64_t *,const uint64_t *);

static void reducer_check(const mpz_t first,const mpz_t second,const mpz_t p)
{
    uint64_t storage[18],a[16];mpz_t v,want,got,twop;
    mpz_inits(v,want,got,twop,NULL);mpz_mul_ui(twop,p,2);
    for (unsigned lane=0;lane<2;++lane) {
        mpz_set(v,lane?second:first);
        for (unsigned j=0;j<8;++j) {
            a[2*j+lane]=mpz_get_ui(v)&UINT64_C(0xfffffffffffff);
            mpz_fdiv_q_2exp(v,v,52);
        }
        if (mpz_sgn(v)) abort();
    }
    storage[0]=storage[17]=UINT64_C(0x928126cab);
    avxpos4_trial_compact_shrink(storage+1,a);
    if (storage[0]!=UINT64_C(0x928126cab)||storage[17]!=storage[0]) abort();
    for (unsigned lane=0;lane<2;++lane) {
        mpz_set_ui(got,0);
        for (int j=7;j>=0;--j) {
            uint64_t digit=storage[1+2*j+lane];if (digit>>52) abort();
            mpz_mul_2exp(got,got,52);mpz_add_ui(got,got,digit);
        }
        if (mpz_cmp(got,twop)>=0) abort();
        mpz_mod(got,got,p);mpz_mod(want,lane?second:first,p);
        if (mpz_cmp(got,want)) abort();
    }
    memcpy(a,storage+1,sizeof(a));
    avxpos4_trial_compact_shrink(storage+1,storage+1);
    /* A second reduction may change p to zero; compare as field values. */
    for (unsigned lane=0;lane<2;++lane) {
        mpz_set_ui(got,0);
        for (int j=7;j>=0;--j) {
            uint64_t digit=storage[1+2*j+lane];if (digit>>52) abort();
            mpz_mul_2exp(got,got,52);mpz_add_ui(got,got,digit);
        }
        if (mpz_cmp(got,twop)>=0) abort();
        mpz_mod(got,got,p);mpz_mod(want,lane?second:first,p);
        if (mpz_cmp(got,want)) abort();
    }
    mpz_clears(v,want,got,twop,NULL);
}

int main(void)
{
    int rc=point1_compact_point_tests();if (rc) return rc;
    mpz_t p,limit,a,b,weight,top,mu,beta;
    mpz_inits(p,limit,a,b,weight,top,mu,beta,NULL);
    mpz_set_str(p,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);
    mpz_mul_ui(limit,p,18);mpz_set_ui(weight,1);mpz_mul_2exp(weight,weight,364);
    mpz_set_ui(beta,1);mpz_mul_2exp(beta,beta,52);mpz_set_ui(mu,42281762278UL);
    unsigned count=0;
    for (unsigned n=0;n<=18;++n) for (int delta=-1;delta<=1;++delta) {
        mpz_mul_ui(a,p,n);
        if (delta<0) mpz_sub_ui(a,a,1);else mpz_add_ui(a,a,(unsigned)delta);
        if (mpz_sgn(a)<0||mpz_cmp(a,limit)>=0) continue;
        mpz_sub_ui(b,limit,1);mpz_sub(b,b,a);reducer_check(a,b,p);++count;
    }
    /* Both ends of every top-digit interval at a quotient transition. */
    for (unsigned q=0;q<=18;++q) for (int offset=-1;offset<=1;++offset) {
        mpz_mul_ui(top,beta,q);mpz_cdiv_q(top,top,mu);
        if (offset<0) mpz_sub_ui(top,top,1);else mpz_add_ui(top,top,(unsigned)offset);
        if (mpz_sgn(top)<0) continue;
        mpz_mul(a,top,weight);mpz_add(b,a,weight);mpz_sub_ui(b,b,1);
        if (mpz_cmp(a,limit)>=0) continue;
        if (mpz_cmp(b,limit)>=0) mpz_sub_ui(b,limit,1);
        reducer_check(a,b,p);++count;
    }
    gmp_randstate_t rng;gmp_randinit_mt(rng);gmp_randseed_ui(rng,0x137913);
    for (unsigned i=0;i<2048;++i) {
        mpz_urandomm(a,rng,limit);mpz_urandomm(b,rng,limit);
        reducer_check(a,b,p);++count;
    }
    gmp_randclear(rng);mpz_clears(p,limit,a,b,weight,top,mu,beta,NULL);
    printf("PASS compact reducer GMP: %u pairs, separate lanes, alias, range and normalized digits\n",count);
    return 0;
}
