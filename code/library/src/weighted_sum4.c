#include "pmul4_internal.h"
#include "field4_internal.h"

static void permute(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *in,__m512i order)
{
    const uint64_t *a=(const uint64_t *)in;uint64_t *b=(uint64_t *)out;
    for (unsigned j=0;j<192;j+=8)
        _mm512_storeu_si512(b+j,_mm512_permutexvar_epi64(order,_mm512_loadu_si512(a+j)));
}
void avxpos4_r52_g2_sum4(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *in)
{
    avxpos4_g2_jac4 a,b;
    permute(&b,in,_mm512_setr_epi64(2,3,0,1,6,7,4,5));
    (void)avxpos4_g2_jac4_add(&a,in,&b);
    permute(&b,&a,_mm512_setr_epi64(4,5,6,7,0,1,2,3));
    (void)avxpos4_g2_jac4_add(out,&a,&b);
}
static void export_one(blst_p2 *out,const avxpos4_g2_jac4 *in)
{
    uint64_t six[64]={0},mont[8][6];
    for (unsigned j=0;j<8;++j) {
        six[8*j]=in->x[8*j];six[8*j+1]=in->x[8*j+1];
        six[8*j+2]=in->y[8*j];six[8*j+3]=in->y[8*j+1];
        six[8*j+4]=in->z[8*j];six[8*j+5]=in->z[8*j+1];
    }
    (void)avxpos4_to_mont384(mont,six,52);memcpy(out,mont,sizeof(*out));
}
int avxpos4_p2_affine_pmul_sum4_mode(blst_p2 *out,const blst_p2_affine in[4],const uint8_t *const scalars[4],size_t nbits,unsigned width,unsigned scan)
{
    if (!out || !in || nbits>512 || width<3 || width>6 || scan>1) return -1;
    avxpos4_g2_jac4 point;avxpos4_pmul4_pack((uint64_t *)&point,in,2);
    if (nbits) (void)avxpos4_r52_g2_pmul4_mode(&point,&point,scalars,nbits,width,scan);
    avxpos4_r52_g2_sum4(&point,&point);export_one(out,&point);return 0;
}
int avxpos4_p2_affine_pmul_sum4(blst_p2 *out,const blst_p2_affine in[4],const uint8_t *const scalars[4],size_t nbits)
{
    if (!out || !in || nbits>512) return -1;
    avxpos4_g2_jac4 point;avxpos4_pmul4_pack((uint64_t *)&point,in,2);
    if (nbits) (void)avxpos4_r52_g2_pmul4(&point,&point,scalars,nbits);
    avxpos4_r52_g2_sum4(&point,&point);export_one(out,&point);return 0;
}
