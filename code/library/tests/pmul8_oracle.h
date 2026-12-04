#ifndef PMUL8_ORACLE_H
#define PMUL8_ORACLE_H
#include "subgroup8_fixtures.h"
#include "artifact_point8_oracle.h"
#include "avxpos4_pmul8.h"
#include "avxpos4_vms8.h"
#include "../src/pmul8_internal.h"
#include "batch_avx.h"
#include "../bench/vms8_prepmul.h"

static inline int pm8_native(uint64_t *out,const uint64_t *in,unsigned group,
    const uint8_t *const scalars[8],size_t bits,unsigned window)
{
    if (group==1) return window?avxpos4_r52_g1_pmul8_window((void *)out,(const void *)in,scalars,bits,window):
        avxpos4_r52_g1_pmul8((void *)out,(const void *)in,scalars,bits);
    return window?avxpos4_r52_g2_pmul8_window((void *)out,(const void *)in,scalars,bits,window):
        avxpos4_r52_g2_pmul8((void *)out,(const void *)in,scalars,bits);
}
static inline void pm8_slow(p8_oracle *out,const p8_oracle *in,unsigned group,const uint8_t *scalar,size_t bits)
{
    mpz_t k;mpz_init(k);
    if (scalar && bits) { mpz_import(k,(bits+7)/8,-1,1,0,0,scalar);mpz_fdiv_r_2exp(k,k,bits); }
    sg8_slow_mul(out,in,group,k);mpz_clear(k);
}
static inline void pm8_old_native(uint64_t *out,const uint64_t *in,unsigned group,
    const uint8_t *const scalars[8],size_t bits)
{
    const uint8_t *ptrs[8];
    for (unsigned i=0;i<8;++i) ptrs[i]=scalars?scalars[i]:NULL;
    if (group==1) pointe1_v8x_mult_w5((void *)out,(const void *)in,ptrs,bits);
    else pointe2_v8x_mult_w5((void *)out,(const void *)in,ptrs,bits);
}
/* Invoke the actual original static affine wrappers exposed by PREPMUL. */
static inline void pm8_old_boundary(void *out,const void *in,unsigned group,
    const uint8_t *const scalars[8],size_t bits)
{
    if (group==1) avxpos4_p1_affine_pmul8_reference(out,in,scalars,bits);
    else avxpos4_p2_affine_pmul8_reference(out,in,scalars,bits);
}
#endif
