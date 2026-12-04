#include "pmul2_internal.h"
#include "point2_internal.h"
void avxpos4_pmul2_pack(uint64_t *out,const void *in,unsigned group)
{
    uint64_t x[4][6],y[4][6];uint8_t finite=0;
    const blst_p1_affine *p1=in;const blst_p2_affine *p2=in;
    for (unsigned lane=0;lane<2;++lane) {
        uint64_t nonzero=0;
        for (unsigned c=0;c<group;++c) {
            const uint64_t *px=group==1?p1[lane].x.l:p2[lane].x.fp[c].l;
            const uint64_t *py=group==1?p1[lane].y.l:p2[lane].y.fp[c].l;
            memcpy(x[group*lane+c],px,sizeof(x[0]));memcpy(y[group*lane+c],py,sizeof(y[0]));
            for (unsigned j=0;j<6;++j) nonzero|=px[j]|py[j];
        }
        finite|=(uint8_t)((1u<<lane)&(0u-(unsigned)((nonzero|(0-nonzero))>>63)));
    }
    if (group==1) {
        p2_g1_xyz p;avxpos4_fp2lane_from_mont384(p.x,(const uint64_t (*)[6])x);
        avxpos4_fp2lane_from_mont384(p.y,(const uint64_t (*)[6])y);p2f_keep(p.z,p2f_one,finite);
        p2_g1_pack((avxpos4_g1_jac2 *)out,&p);
    } else {
        p2_g2_xyz p;p2c_from_mont384(p.x,(const uint64_t (*)[2][6])x);
        p2c_from_mont384(p.y,(const uint64_t (*)[2][6])y);p2c_keep(p.z,p2c_one,finite);
        p2_g2_pack((avxpos4_g2_jac2 *)out,&p);
    }
}
static void unpack(void *out,const uint64_t *in,unsigned group)
{ (void)avxpos4_point2_to_mont384(out,in,avxpos4_point2_select(group,"jacobian","add")); }
int avxpos4_p1_affine_pmul2_mode(blst_p1 out[2],const blst_p1_affine in[2],const uint8_t *const scalars[2],size_t nbits,unsigned width,unsigned scan)
{
    if (!out || !in || nbits>512 || width<3 || width>6 || scan>1) return -1;
    avxpos4_g1_jac2 point;avxpos4_pmul2_pack((uint64_t *)&point,in,1);
    if (nbits) (void)avxpos4_r52_g1_pmul2_mode(&point,&point,scalars,nbits,width,scan);
    unpack(out,(const uint64_t *)&point,1);return 0;
}
int avxpos4_p2_affine_pmul2_mode(blst_p2 out[2],const blst_p2_affine in[2],const uint8_t *const scalars[2],size_t nbits,unsigned width,unsigned scan)
{
    if (!out || !in || nbits>512 || width<3 || width>6 || scan>1) return -1;
    avxpos4_g2_jac2 point;avxpos4_pmul2_pack((uint64_t *)&point,in,2);
    if (nbits) (void)avxpos4_r52_g2_pmul2_mode(&point,&point,scalars,nbits,width,scan);
    unpack(out,(const uint64_t *)&point,2);return 0;
}
int avxpos4_p1_affine_pmul2(blst_p1 out[2],const blst_p1_affine in[2],const uint8_t *const scalars[2],size_t nbits)
{
    return avxpos4_p1_affine_pmul2_mode(out,in,scalars,nbits,
        nbits==64?AVXPOS4_PMUL2_G1_WINDOW64:5,nbits==64?AVXPOS4_PMUL2_G1_BOUNDARY_SCAN:0);
}
int avxpos4_p2_affine_pmul2(blst_p2 out[2],const blst_p2_affine in[2],const uint8_t *const scalars[2],size_t nbits)
{
    return avxpos4_p2_affine_pmul2_mode(out,in,scalars,nbits,
        nbits==64?AVXPOS4_PMUL2_G2_WINDOW64:5,nbits==64?AVXPOS4_PMUL2_G2_BOUNDARY_SCAN:0);
}
