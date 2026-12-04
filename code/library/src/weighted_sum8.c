#include "weighted_sum8_internal.h"
#include "pmul8_internal.h"
#include "native_transport.h"
#include <immintrin.h>
static void wide_permute(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *in,unsigned step)
{
    uint64_t order[8];for (unsigned l=0;l<8;++l) order[l]=l^step;
    __m512i idx=_mm512_loadu_si512(order);
    const uint64_t *a=(const uint64_t *)in;uint64_t *b=(uint64_t *)out;
    for (unsigned j=0;j<384;j+=8) _mm512_storeu_si512(b+j,_mm512_permutexvar_epi64(idx,_mm512_loadu_si512(a+j)));
}
void avxpos4_r52_g2_sum8_mode(avxpos4_g2_jac1 *out,const avxpos4_g2_jac8 *in,unsigned mode)
{
    if (mode) {
        avxpos4_g2_jac8 a=*in,b;
        for (unsigned step=1;step<=4;step*=2) {
            wide_permute(&b,&a,step);(void)avxpos4_g2_jac8_add(&a,&a,&b,52);
        }
        avxpos4_g2_8_to_1(out,&a,0);
    } else {
        avxpos4_g2_jac4 a4,b4;avxpos4_g2_jac2 a2,b2;avxpos4_g2_jac1 a1,b1;
        avxpos4_g2_8_to_4(&a4,in,0);avxpos4_g2_8_to_4(&b4,in,4);
        (void)avxpos4_g2_jac4_add(&a4,&a4,&b4);
        avxpos4_g2_4_to_2(&a2,&a4,0);avxpos4_g2_4_to_2(&b2,&a4,2);
        avxpos4_g2_jac2_add(&a2,&a2,&b2);
        avxpos4_g2_2_to_1(&a1,&a2,0);avxpos4_g2_2_to_1(&b1,&a2,1);
        avxpos4_g2_jac1_add(out,&a1,&b1);
    }
}
void avxpos4_r52_g2_sum8(avxpos4_g2_jac1 *out,const avxpos4_g2_jac8 *in)
{ avxpos4_r52_g2_sum8_mode(out,in,0); }
int avxpos4_p2_affine_pmul_sum8_mode(blst_p2 *out,const blst_p2_affine in[8],
    const uint8_t *const scalars[8],size_t nbits,unsigned mode)
{
    if (!out || !in || nbits>512 || mode>1) return -1;
    avxpos4_g2_jac8 p;avxpos4_g2_jac1 sum;
    avxpos4_pmul8_pack((uint64_t *)&p,in,2);
    if (nbits) (void)avxpos4_r52_g2_pmul8(&p,&p,scalars,nbits);
    avxpos4_r52_g2_sum8_mode(&sum,&p,mode);
    (void)avxpos4_point1_to_mont384((uint64_t *)out,(const uint64_t *)&sum,avxpos4_point1_select(2,"jacobian","add"));
    return 0;
}
int avxpos4_p2_affine_pmul_sum8(blst_p2 *out,const blst_p2_affine in[8],
    const uint8_t *const scalars[8],size_t nbits)
{ return avxpos4_p2_affine_pmul_sum8_mode(out,in,scalars,nbits,0); }
