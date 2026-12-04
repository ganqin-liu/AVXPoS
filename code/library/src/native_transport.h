#ifndef AVXPOS4_NATIVE_TRANSPORT_H
#define AVXPOS4_NATIVE_TRANSPORT_H
#include "avxpos4_jacobian8.h"
#include "avxpos4_point4.h"
#include "avxpos4_point2.h"
#include "avxpos4_point1.h"
/* Pure coordinate-preserving R52 layout changes, no field conversion.
 * All source/destination buffers are disjoint. Offsets are public. */
static inline void avxpos4_g2_8_to_4(avxpos4_g2_jac4 *out,const avxpos4_g2_jac8 *in,unsigned first)
{
    const uint64_t *a[3]={in->x,in->y,in->z};uint64_t *b[3]={out->x,out->y,out->z};
    for (unsigned k=0;k<3;++k) for (unsigned j=0;j<8;++j)
        for (unsigned l=0;l<4;++l) for (unsigned c=0;c<2;++c)
            b[k][8*j+2*l+c]=a[k][64*c+8*j+first+l];
}
static inline void avxpos4_g2_4_to_2(avxpos4_g2_jac2 *out,const avxpos4_g2_jac4 *in,unsigned first)
{
    for (unsigned j=0;j<8;++j) for (unsigned l=0;l<2;++l) for (unsigned c=0;c<2;++c) {
        unsigned s=8*j+2*(first+l)+c,d=8*j+2*l+c;
        out->xy[d]=in->y[s];out->xy[d+4]=in->x[s];
        out->zz[d]=in->z[s];out->zz[d+4]=in->z[s];
    }
}
static inline void avxpos4_g2_2_to_1(avxpos4_g2_jac1 *out,const avxpos4_g2_jac2 *in,unsigned lane)
{
    for (unsigned j=0;j<8;++j) for (unsigned c=0;c<2;++c) {
        unsigned s=8*j+2*lane+c,d=4*j+c;
        out->xy[d]=in->xy[s];out->xy[d+2]=in->xy[s+4];
        out->zz[d]=in->zz[s];out->zz[d+2]=in->zz[s];
    }
}
static inline void avxpos4_g2_4_to_1(avxpos4_g2_jac1 *out,const avxpos4_g2_jac4 *in,unsigned lane)
{
    for (unsigned j=0;j<8;++j) for (unsigned c=0;c<2;++c) {
        unsigned s=8*j+2*lane+c,d=4*j+c;
        out->xy[d]=in->y[s];out->xy[d+2]=in->x[s];
        out->zz[d]=in->z[s];out->zz[d+2]=in->z[s];
    }
}
static inline void avxpos4_g2_8_to_1(avxpos4_g2_jac1 *out,const avxpos4_g2_jac8 *in,unsigned lane)
{
    for (unsigned j=0;j<8;++j) for (unsigned c=0;c<2;++c) {
        unsigned s=64*c+8*j+lane,d=4*j+c;
        out->xy[d]=in->y[s];out->xy[d+2]=in->x[s];
        out->zz[d]=in->z[s];out->zz[d+2]=in->z[s];
    }
}
#endif
