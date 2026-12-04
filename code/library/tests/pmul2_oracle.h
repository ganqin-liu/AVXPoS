#ifndef PMUL2_ORACLE_H
#define PMUL2_ORACLE_H
#include "pmul8_oracle.h"
#include "point2_oracle.h"
#include "../src/pmul2_internal.h"
void avxpos4_p1_affine_pmul2_reference(blst_p1 [2],const blst_p1_affine [2],const uint8_t *const [2],size_t);
void avxpos4_p2_affine_pmul2_reference(blst_p2 [2],const blst_p2_affine [2],const uint8_t *const [2],size_t);
static inline int pm2_native(uint64_t *out,const uint64_t *in,unsigned group,
    const uint8_t *const scalars[2],size_t bits,unsigned window,unsigned scan)
{
    if (group==1) return window?avxpos4_r52_g1_pmul2_mode((void *)out,(const void *)in,scalars,bits,window,scan):
        avxpos4_r52_g1_pmul2((void *)out,(const void *)in,scalars,bits);
    return window?avxpos4_r52_g2_pmul2_mode((void *)out,(const void *)in,scalars,bits,window,scan):
        avxpos4_r52_g2_pmul2((void *)out,(const void *)in,scalars,bits);
}
static inline int pm2_boundary(void *out,const void *in,unsigned group,
    const uint8_t *const scalars[2],size_t bits,unsigned window,unsigned scan)
{
    if (group==1) return window?avxpos4_p1_affine_pmul2_mode(out,in,scalars,bits,window,scan):
        avxpos4_p1_affine_pmul2(out,in,scalars,bits);
    return window?avxpos4_p2_affine_pmul2_mode(out,in,scalars,bits,window,scan):
        avxpos4_p2_affine_pmul2(out,in,scalars,bits);
}
static inline void pm2_old_boundary(void *out,const void *in,unsigned group,
    const uint8_t *const scalars[2],size_t bits)
{
    if (group==1) avxpos4_p1_affine_pmul2_reference(out,in,scalars,bits);
    else avxpos4_p2_affine_pmul2_reference(out,in,scalars,bits);
}
#endif
