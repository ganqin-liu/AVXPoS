#ifndef PMUL1_ORACLE_H
#define PMUL1_ORACLE_H
#include "pmul8_oracle.h"
#include "point1_oracle.h"
#include "../src/pmul1_internal.h"
static inline int pm1_native(uint64_t *out,const uint64_t *in,unsigned group,
    const uint8_t *scalar,size_t bits,unsigned window,unsigned scan)
{
    if (group==1) return window?avxpos4_r52_g1_pmul1_mode((void *)out,(const void *)in,scalar,bits,window,scan):avxpos4_r52_g1_pmul1((void *)out,(const void *)in,scalar,bits);
    return window?avxpos4_r52_g2_pmul1_mode((void *)out,(const void *)in,scalar,bits,window,scan):avxpos4_r52_g2_pmul1((void *)out,(const void *)in,scalar,bits);
}
static inline int pm1_boundary(void *out,const void *in,unsigned group,
    const uint8_t *scalar,size_t bits,unsigned window,unsigned scan)
{
    if (group==1) return window?avxpos4_p1_affine_pmul1_mode(out,in,scalar,bits,window,scan):avxpos4_p1_affine_pmul1(out,in,scalar,bits);
    return window?avxpos4_p2_affine_pmul1_mode(out,in,scalar,bits,window,scan):avxpos4_p2_affine_pmul1(out,in,scalar,bits);
}
#endif
