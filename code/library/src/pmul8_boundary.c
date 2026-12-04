#include "avxpos4_pmul8.h"
#include "pmul8_internal.h"
#include "avxpos4_vms8.h"
#include <string.h>
#include "generated/pmul8_data.h"

void avxpos4_pmul8_pack(uint64_t *out,const void *in,unsigned group)
{
    uint64_t mont[8][6];
    const blst_p1_affine *p1=in;const blst_p2_affine *p2=in;
    uint8_t finite=0;
    for (unsigned xy=0;xy<2;++xy) for (unsigned c=0;c<group;++c) {
        for (unsigned lane=0;lane<8;++lane) {
            const uint64_t *v=group==1?(xy?p1[lane].y.l:p1[lane].x.l):
                (xy?p2[lane].y.fp[c].l:p2[lane].x.fp[c].l);
            uint64_t nz=0;memcpy(mont[lane],v,sizeof(mont[lane]));
            for (unsigned j=0;j<6;++j) nz|=v[j];
            finite|=(uint8_t)((1u<<lane)&(0u-(unsigned)((nz|(0-nz))>>63)));
        }
        (void)avxpos4_from_mont384(out+(xy*group+c)*64,mont,52);
    }
    memset(out+128*group,0,64*group*sizeof(*out));
    for (unsigned lane=0;lane<8;++lane) for (unsigned j=0;j<8;++j)
        out[128*group+8*j+lane]=pmul_one[j]&(0-UINT64_C(1)*((finite>>lane)&1));
}
void avxpos4_pmul8_unpack(void *out,const uint64_t *in,unsigned group)
{
    uint64_t mont[8][6];blst_p1 *p1=out;blst_p2 *p2=out;
    for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<group;++c) {
        (void)avxpos4_to_mont384(mont,in+(xyz*group+c)*64,52);
        for (unsigned lane=0;lane<8;++lane) {
            uint64_t *v=group==1?(xyz==0?p1[lane].x.l:xyz==1?p1[lane].y.l:p1[lane].z.l):
                (xyz==0?p2[lane].x.fp[c].l:xyz==1?p2[lane].y.fp[c].l:p2[lane].z.fp[c].l);
            memcpy(v,mont[lane],sizeof(mont[lane]));
        }
    }
}
int avxpos4_p1_affine_pmul8(blst_p1 out[8],const blst_p1_affine in[8],
    const uint8_t *const scalars[8],size_t nbits)
{
    if (!out || !in || nbits>512) return -1;
    avxpos4_g1_jac8 p;avxpos4_pmul8_pack((uint64_t *)&p,in,1);
    /* The legacy affine VMS wrapper defines nbits=0 as no weighting, in
     * contrast to the native multiplication's mathematical zero scalar. */
    if (nbits) (void)avxpos4_r52_g1_pmul8(&p,&p,scalars,nbits);
    avxpos4_pmul8_unpack(out,(const uint64_t *)&p,1);return 0;
}
int avxpos4_p2_affine_pmul8(blst_p2 out[8],const blst_p2_affine in[8],
    const uint8_t *const scalars[8],size_t nbits)
{
    if (!out || !in || nbits>512) return -1;
    avxpos4_g2_jac8 p;avxpos4_pmul8_pack((uint64_t *)&p,in,2);
    if (nbits) (void)avxpos4_r52_g2_pmul8(&p,&p,scalars,nbits);
    avxpos4_pmul8_unpack(out,(const uint64_t *)&p,2);return 0;
}
