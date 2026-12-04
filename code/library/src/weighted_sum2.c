#include "pmul2_internal.h"
#include "point2_internal.h"
void avxpos4_r52_g2_sum2(avxpos4_g2_jac2 *out,const avxpos4_g2_jac2 *in)
{
    avxpos4_g2_jac2 other;
    const __m512i order=_mm512_setr_epi64(2,3,0,1,6,7,4,5);
    const uint64_t *a=(const uint64_t *)in;uint64_t *b=(uint64_t *)&other;
    for (unsigned j=0;j<128;j+=8) _mm512_storeu_si512(b+j,_mm512_permutexvar_epi64(order,_mm512_loadu_si512(a+j)));
    avxpos4_g2_jac2_add(out,in,&other);
}
static void export_one(blst_p2 *out,const avxpos4_g2_jac2 *in)
{
    /* Six useful Fp coordinates in one eight-Fp transport. */
    uint64_t six[64]={0},mont[8][6];
    for (unsigned j=0;j<8;++j) {
        six[8*j]=in->xy[8*j+4];six[8*j+1]=in->xy[8*j+5];
        six[8*j+2]=in->xy[8*j];six[8*j+3]=in->xy[8*j+1];
        six[8*j+4]=in->zz[8*j];six[8*j+5]=in->zz[8*j+1];
    }
    (void)avxpos4_to_mont384(mont,six,52);memcpy(out,mont,sizeof(*out));
}
int avxpos4_p2_affine_pmul_sum2_mode(blst_p2 *out,const blst_p2_affine in[2],const uint8_t *const scalars[2],size_t nbits,unsigned width,unsigned scan)
{
    if (!out || !in || nbits>512 || width<3 || width>6 || scan>1) return -1;
    avxpos4_g2_jac2 point;avxpos4_pmul2_pack((uint64_t *)&point,in,2);
    if (nbits) (void)avxpos4_r52_g2_pmul2_mode(&point,&point,scalars,nbits,width,scan);
    avxpos4_r52_g2_sum2(&point,&point);export_one(out,&point);return 0;
}
int avxpos4_p2_affine_pmul_sum2(blst_p2 *out,const blst_p2_affine in[2],const uint8_t *const scalars[2],size_t nbits)
{
    return avxpos4_p2_affine_pmul_sum2_mode(out,in,scalars,nbits,
        nbits==64?AVXPOS4_PMUL2_G2_WINDOW64:5,nbits==64?AVXPOS4_PMUL2_G2_BOUNDARY_SCAN:0);
}
