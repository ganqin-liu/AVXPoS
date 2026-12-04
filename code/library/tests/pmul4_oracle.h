#ifndef PMUL4_ORACLE_H
#define PMUL4_ORACLE_H
#include "pmul8_oracle.h"
#include "point4_oracle.h"
#include "../src/pmul4_internal.h"
void avxpos4_p1_affine_pmul4_reference(blst_p1 [4],const blst_p1_affine [4],const uint8_t *const [4],size_t);
void avxpos4_p2_affine_pmul4_reference(blst_p2 [4],const blst_p2_affine [4],const uint8_t *const [4],size_t);
static inline int pm4_native(uint64_t *out,const uint64_t *in,unsigned group,
    const uint8_t *const scalars[4],size_t bits,unsigned window,unsigned scan)
{
    if (group==1) return window?avxpos4_r52_g1_pmul4_mode((void *)out,(const void *)in,scalars,bits,window,scan):
        avxpos4_r52_g1_pmul4((void *)out,(const void *)in,scalars,bits);
    return window?avxpos4_r52_g2_pmul4_mode((void *)out,(const void *)in,scalars,bits,window,scan):
        avxpos4_r52_g2_pmul4((void *)out,(const void *)in,scalars,bits);
}
static inline int pm4_boundary(void *out,const void *in,unsigned group,
    const uint8_t *const scalars[4],size_t bits,unsigned window,unsigned scan)
{
    if (group==1) return window?avxpos4_p1_affine_pmul4_mode(out,in,scalars,bits,window,scan):
        avxpos4_p1_affine_pmul4(out,in,scalars,bits);
    return window?avxpos4_p2_affine_pmul4_mode(out,in,scalars,bits,window,scan):
        avxpos4_p2_affine_pmul4(out,in,scalars,bits);
}
static inline void pm4_old_boundary(void *out,const void *in,unsigned group,
    const uint8_t *const scalars[4],size_t bits)
{
    if (group==1) avxpos4_p1_affine_pmul4_reference(out,in,scalars,bits);
    else avxpos4_p2_affine_pmul4_reference(out,in,scalars,bits);
}
#endif
