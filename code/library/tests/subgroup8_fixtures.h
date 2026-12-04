#ifndef SUBGROUP8_FIXTURES_H
#define SUBGROUP8_FIXTURES_H
#include "jacobian8_oracle.h"
#include <gmp.h>

/* Generic binary ladder: no GLV, subgroup assumption, or fixed-|x| chain. */
static inline void sg8_slow_mul(p8_oracle *out,const p8_oracle *in,unsigned group,const mpz_t scalar)
{
    p8_oracle result;memset(&result,0,sizeof(result));
    for (size_t bit=mpz_sizeinbase(scalar,2);bit--;) {
        p8_double(&result,&result,group);
        if (mpz_tstbit(scalar,bit)) p8_add(&result,&result,in,group);
    }
    *out=result;
}
static inline void sg8_order(mpz_t order,unsigned group)
{
    if (group==1) {
        mpz_set_str(order,"1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab",16);
        mpz_t absx;mpz_init_set_str(absx,"d201000000010000",16);mpz_add(order,order,absx);mpz_clear(absx);
    } else {
        mpz_t r;mpz_init_set_str(r,"73eda753299d7d483339d80809a1d80553bda402fffe5bfeffffffff00000001",16);
        mpz_set_str(order,"5d543a95414e7f1091d50792876a202cd91de4547085abaa68a205b2e5a7ddfa628f1cb4d9e82ef21537e293a6691ae1616ec6e786f0c70cf1c38e31c7238e5",16);
        mpz_mul(order,order,r);mpz_clear(r);
    }
}
static inline void sg8_torsion(p8_oracle *out,unsigned group,unsigned prime)
{
    mpz_t cofactor,q;mpz_init(cofactor);mpz_init_set_ui(q,prime);sg8_order(cofactor,group);
    unsigned valuation=0;
    while (mpz_divisible_ui_p(cofactor,prime)) { mpz_divexact_ui(cofactor,cofactor,prime);++valuation; }
    if (!valuation) abort();
    for (unsigned attempt=0;attempt<64;++attempt) {
        p8_oracle seed,next;p8_seed(&seed,group,UINT64_C(71837)+997*attempt,1);
        sg8_slow_mul(out,&seed,group,cofactor);
        if (p8_inf(out,group)) continue;
        for (unsigned step=0;step<valuation;++step) {
            sg8_slow_mul(&next,out,group,q);
            if (p8_inf(&next,group)) { mpz_clear(cofactor);mpz_clear(q);return; }
            *out=next;
        }
        abort();
    }
    abort();
}
static inline int sg8_slow_member(const p8_oracle *point,unsigned group)
{
    mpz_t r;mpz_init_set_str(r,"73eda753299d7d483339d80809a1d80553bda402fffe5bfeffffffff00000001",16);
    p8_oracle result;sg8_slow_mul(&result,point,group,r);mpz_clear(r);return p8_inf(&result,group);
}
#endif
