#include "pmul1_internal.h"

#define BOUNDARY(G) \
int avxpos4_p##G##_affine_pmul1_mode(blst_p##G *out,const blst_p##G##_affine *in,const uint8_t *scalar,size_t nbits,unsigned width,unsigned scan) \
{ \
    if (!out || !in || nbits>512 || width<3 || width>6 || scan>1) return -1; \
    blst_p##G point;avxpos4_g##G##_jac1 native; \
    const avxpos4_point1_kernel *k=avxpos4_point1_select(G,"jacobian","add"); \
    blst_p##G##_from_affine(&point,in); \
    avxpos4_point1_from_mont384((uint64_t *)&native,(const uint64_t *)&point,k); \
    if (nbits) avxpos4_r52_g##G##_pmul1_mode(&native,&native,scalar,nbits,width,scan); \
    avxpos4_point1_to_mont384((uint64_t *)out,(const uint64_t *)&native,k);return 0; \
} \
int avxpos4_p##G##_affine_pmul1(blst_p##G *out,const blst_p##G##_affine *in,const uint8_t *scalar,size_t nbits) \
{ \
    return avxpos4_p##G##_affine_pmul1_mode(out,in,scalar,nbits,nbits==64?AVXPOS4_PMUL1_G##G##_BOUNDARY_WINDOW64:5,nbits==64?AVXPOS4_PMUL1_G##G##_BOUNDARY_SCAN:0); \
} \
int avxpos4_p##G##_pmul1_mont384(blst_p##G *out,const blst_p##G *in,const uint8_t *scalar,size_t nbits) \
{ \
    if (!out || !in || nbits>512) return -1; \
    avxpos4_g##G##_jac1 native;const avxpos4_point1_kernel *k=avxpos4_point1_select(G,"jacobian","add"); \
    avxpos4_point1_from_mont384((uint64_t *)&native,(const uint64_t *)in,k); \
    avxpos4_r52_g##G##_pmul1_mode(&native,&native,scalar,nbits,nbits==64?AVXPOS4_PMUL1_G##G##_BOUNDARY_WINDOW64:5,nbits==64?AVXPOS4_PMUL1_G##G##_BOUNDARY_SCAN:0); \
    avxpos4_point1_to_mont384((uint64_t *)out,(const uint64_t *)&native,k);return 0; \
}
BOUNDARY(1)
BOUNDARY(2)
#undef BOUNDARY
