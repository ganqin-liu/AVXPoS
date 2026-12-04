#ifndef JACOBIAN8_ORACLE_H
#define JACOBIAN8_ORACLE_H
#include "point8_oracle.h"
#include "avxpos4_jacobian8.h"

/* Test/benchmark conversions only; the point library does not link BLST. */
static inline void j8_pack(uint64_t *out,const p8_oracle in[8],unsigned group,unsigned radix,unsigned salt)
{
    blst_fp2 h[8][3];memset(h,0,sizeof(h));
    for (unsigned lane=0;lane<8;++lane) {
        if (p8_inf(&in[lane],group)) {
            /* Jacobian infinity deliberately permits arbitrary X and Y. */
            for (unsigned c=0;c<group;++c) {
                p8_small(&h[lane][0].fp[c],salt+lane+17+c);
                p8_small(&h[lane][1].fp[c],salt+lane+23+c);
            }
        } else if (group==1) {
            h[lane][0].fp[0]=in[lane].p1.x;
            h[lane][1].fp[0]=in[lane].p1.y;
            h[lane][2].fp[0]=in[lane].p1.z;
        } else {
            h[lane][0]=in[lane].p2.x;
            h[lane][1]=in[lane].p2.y;
            h[lane][2]=in[lane].p2.z;
        }
        blst_fp2 scale,square,cube;
        p8_small(&scale.fp[0],salt+lane+1);p8_small(&scale.fp[1],salt+lane+3);
        if (group==1) {
            blst_fp_sqr(&square.fp[0],&scale.fp[0]);
            blst_fp_mul(&cube.fp[0],&square.fp[0],&scale.fp[0]);
            blst_fp_mul(&h[lane][0].fp[0],&h[lane][0].fp[0],&square.fp[0]);
            blst_fp_mul(&h[lane][1].fp[0],&h[lane][1].fp[0],&cube.fp[0]);
            blst_fp_mul(&h[lane][2].fp[0],&h[lane][2].fp[0],&scale.fp[0]);
        } else {
            blst_fp2_sqr(&square,&scale);blst_fp2_mul(&cube,&square,&scale);
            blst_fp2_mul(&h[lane][0],&h[lane][0],&square);
            blst_fp2_mul(&h[lane][1],&h[lane][1],&cube);
            blst_fp2_mul(&h[lane][2],&h[lane][2],&scale);
        }
    }
    for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<group;++c) {
        uint64_t mont[8][6];
        for (unsigned lane=0;lane<8;++lane) memcpy(mont[lane],h[lane][xyz].fp[c].l,sizeof(mont[lane]));
        if (avxpos4_from_mont384(out+(xyz*group+c)*64,mont,radix)) abort();
    }
    p8_representative(out,radix,192*group,salt);
}
static inline int j8_unpack(p8_oracle out[8],const uint64_t *in,unsigned group,unsigned radix)
{
    blst_fp2 h[8][3];memset(h,0,sizeof(h));
    for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<group;++c) {
        uint64_t mont[8][6];
        if (avxpos4_to_mont384(mont,in+(xyz*group+c)*64,radix)) abort();
        for (unsigned lane=0;lane<8;++lane) memcpy(h[lane][xyz].fp[c].l,mont[lane],sizeof(mont[lane]));
    }
    for (unsigned lane=0;lane<8;++lane) {
        if (group==1) {
            out[lane].p1.x=h[lane][0].fp[0];out[lane].p1.y=h[lane][1].fp[0];out[lane].p1.z=h[lane][2].fp[0];
        } else {
            out[lane].p2.x=h[lane][0];out[lane].p2.y=h[lane][1];out[lane].p2.z=h[lane][2];
        }
    }
    return 1;
}
#endif
