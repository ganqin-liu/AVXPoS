#include "frontend1_compat.h"
#include "pmul1_internal.h"
#include <string.h>
static int xzero(const uint64_t *x,unsigned n)
{ uint64_t any=0;for (unsigned i=0;i<n;++i) any|=x[i];return any==0; }
uint64_t avxpos4_p1_affine_groupcheck1_compat(const blst_p1_affine *in)
{
    if (!in) return 0;
    /* Legacy local import uses X alone as the infinity sentinel. Its G1
     * predicate accepts infinity, including the finite order-3 X=0 input. */
    return xzero(in->x.l,6)?1:avxpos4_p1_affine_groupcheck1(in);
}
uint64_t avxpos4_p2_affine_groupcheck1_compat(const blst_p2_affine *in)
{
    if (!in) return 0;
    return xzero((const uint64_t *)&in->x,12)?0:avxpos4_p2_affine_groupcheck1(in);
}
#define COMPAT(G) \
void avxpos4_p##G##_affine_pmul1_compat(blst_p##G *out,const blst_p##G##_affine *in,const uint8_t *scalar,size_t bits) \
{ \
    if (scalar && bits==64 && !xzero((const uint64_t *)&in->x,6*G)) { \
        (void)avxpos4_p##G##_affine_pmul1(out,in,scalar,bits);return; \
    } \
    blst_p##G point;blst_p##G##_from_affine(&point,in); \
    if (xzero((const uint64_t *)&in->x,6*G)) memset(&point.z,0,sizeof(point.z)); \
    if (!scalar || !bits) { *out=point;return; } \
    (void)avxpos4_p##G##_pmul1_mont384(out,&point,scalar,bits); \
}
COMPAT(1)
COMPAT(2)
#undef COMPAT
