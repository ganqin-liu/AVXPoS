#ifndef POINT8_ORACLE_H
#define POINT8_ORACLE_H
/* Test/benchmark boundary helpers only. The point library has no BLST dependency. */
#include "avxpos4_point8.h"
#include "blst.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef union { blst_p1 p1; blst_p2 p2; } p8_oracle;
static inline void p8_small(blst_fp *r,uint64_t v)
{
    uint64_t a[6]={v,0,0,0,0,0};blst_fp_from_uint64(r,a);
}
static inline int p8_fp_zero(const blst_fp *a)
{
    uint64_t x=0;for (unsigned i=0;i<6;++i) x|=a->l[i];return x==0;
}
static inline int p8_fp2_zero(const blst_fp2 *a)
{ return p8_fp_zero(&a->fp[0])&&p8_fp_zero(&a->fp[1]); }
static inline int p8_inf(const p8_oracle *a,unsigned group)
{ return group==1?blst_p1_is_inf(&a->p1):blst_p2_is_inf(&a->p2); }
static inline int p8_equal(const p8_oracle *a,const p8_oracle *b,unsigned group)
{ return group==1?blst_p1_is_equal(&a->p1,&b->p1):blst_p2_is_equal(&a->p2,&b->p2); }
static inline int p8_on_curve(const p8_oracle *a,unsigned group)
{ return group==1?blst_p1_on_curve(&a->p1):blst_p2_on_curve(&a->p2); }
static inline void p8_negate(p8_oracle *a,unsigned group)
{ if (group==1) blst_p1_cneg(&a->p1,1);else blst_p2_cneg(&a->p2,1); }
static inline void p8_double(p8_oracle *r,const p8_oracle *a,unsigned group)
{ if (group==1) blst_p1_double(&r->p1,&a->p1);else blst_p2_double(&r->p2,&a->p2); }
static inline void p8_add(p8_oracle *r,const p8_oracle *a,const p8_oracle *b,unsigned group)
{
    /* This local BLST fork has an extra curve-a argument on add_or_double.
     * Use its independent Jacobian add/double interfaces with explicit cases. */
    if (p8_equal(a,b,group)) p8_double(r,a,group);
    else if (group==1) blst_p1_add(&r->p1,&a->p1,&b->p1);
    else blst_p2_add(&r->p2,&a->p2,&b->p2);
}
static inline void p8_seed(p8_oracle *r,unsigned group,uint64_t seed,int full_curve)
{
    memset(r,0,sizeof(*r));
    if (!full_curve) {
        unsigned char scalar[32];
        for (unsigned i=0;i<32;++i) {
            seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;scalar[i]=(unsigned char)seed;
        }
        scalar[31]&=0x3f;
        if (group==1) blst_p1_mult(&r->p1,blst_p1_generator(),scalar,254);
        else blst_p2_mult(&r->p2,blst_p2_generator(),scalar,254);
    } else if (group==1) {
        blst_p1_affine a;blst_fp rhs,b;
        p8_small(&b,4);
        do {
            p8_small(&a.x,seed++);blst_fp_sqr(&rhs,&a.x);blst_fp_mul(&rhs,&rhs,&a.x);
            blst_fp_add(&rhs,&rhs,&b);
        } while (!blst_fp_sqrt(&a.y,&rhs));
        blst_p1_from_affine(&r->p1,&a);
    } else {
        blst_p2_affine a;blst_fp2 rhs,b;
        p8_small(&b.fp[0],4);p8_small(&b.fp[1],4);
        do {
            p8_small(&a.x.fp[0],seed++);p8_small(&a.x.fp[1],seed^UINT64_C(0x5b17));
            blst_fp2_sqr(&rhs,&a.x);blst_fp2_mul(&rhs,&rhs,&a.x);blst_fp2_add(&rhs,&rhs,&b);
        } while (!blst_fp2_sqrt(&a.y,&rhs));
        blst_p2_from_affine(&r->p2,&a);
    }
    if (!p8_on_curve(r,group)) abort();
}
static inline uint64_t p8_pdigit(unsigned radix,unsigned j)
{
    const uint64_t p[6]={UINT64_C(0xb9feffffffffaaab),UINT64_C(0x1eabfffeb153ffff),
        UINT64_C(0x6730d2a0f6b0f624),UINT64_C(0x64774b84f38512bf),
        UINT64_C(0x4b1ba7b6434bacd7),UINT64_C(0x1a0111ea397fe69a)};
    unsigned pos=j*radix/64,shift=j*radix%64;
    uint64_t d=p[pos]>>shift;
    if (shift && pos+1<6) d|=p[pos+1]<<(64-shift);
    return d&((UINT64_C(1)<<radix)-1);
}
static inline void p8_representative(uint64_t *a,unsigned radix,unsigned words,unsigned salt)
{
    uint64_t mask=(UINT64_C(1)<<radix)-1;
    for (unsigned c=0;c<words/64;++c) for (unsigned lane=0;lane<8;++lane) {
        uint64_t d[8],borrow=0;
        for (unsigned j=0;j<8;++j) {
            uint64_t x=a[c*64+j*8+lane]-p8_pdigit(radix,j)-borrow;
            borrow=x>>63;d[j]=x&mask;
        }
        if (!borrow) for (unsigned j=0;j<8;++j) a[c*64+j*8+lane]=d[j];
        if ((lane+c+salt)&1) {
            uint64_t carry=0;
            for (unsigned j=0;j<8;++j) {
                uint64_t x=a[c*64+j*8+lane]+p8_pdigit(radix,j)+carry;
                a[c*64+j*8+lane]=x&mask;carry=x>>radix;
            }
            if (carry) abort();
        }
    }
}
static inline int p8_range(const uint64_t *a,unsigned radix,unsigned words)
{
    uint64_t twice[8],carry=0;
    for (unsigned j=0;j<8;++j) {
        uint64_t v=2*p8_pdigit(radix,j)+carry;
        twice[j]=v&((UINT64_C(1)<<radix)-1);carry=v>>radix;
    }
    for (unsigned c=0;c<words/64;++c) for (unsigned lane=0;lane<8;++lane) {
        int less=0;
        for (int j=7;j>=0;--j) {
            uint64_t v=a[c*64+(unsigned)j*8+lane];
            if (v>>radix) return 0;
            if (!less) {
                if (v>twice[j]) return 0;
                if (v<twice[j]) less=1;
            }
        }
        if (!less) return 0;
    }
    return 1;
}
static inline void p8_pack(uint64_t *out,const p8_oracle in[8],unsigned group,unsigned radix,unsigned salt)
{
    blst_fp2 h[8][3];memset(h,0,sizeof(h));
    for (unsigned lane=0;lane<8;++lane) {
        if (p8_inf(&in[lane],group)) p8_small(&h[lane][1].fp[0],1);
        else if (group==1) {
            blst_fp z2;
            blst_fp_sqr(&z2,&in[lane].p1.z);
            blst_fp_mul(&h[lane][0].fp[0],&in[lane].p1.x,&in[lane].p1.z);
            h[lane][1].fp[0]=in[lane].p1.y;
            blst_fp_mul(&h[lane][2].fp[0],&z2,&in[lane].p1.z);
        } else {
            blst_fp2 z2;
            blst_fp2_sqr(&z2,&in[lane].p2.z);
            blst_fp2_mul(&h[lane][0],&in[lane].p2.x,&in[lane].p2.z);
            h[lane][1]=in[lane].p2.y;
            blst_fp2_mul(&h[lane][2],&z2,&in[lane].p2.z);
        }
        /* Homogeneous rescaling exercises arbitrary, unequal Z and scaled O. */
        blst_fp2 scale;
        p8_small(&scale.fp[0],salt+lane+1);p8_small(&scale.fp[1],salt+lane+3);
        for (unsigned xyz=0;xyz<3;++xyz) {
            if (group==1) blst_fp_mul(&h[lane][xyz].fp[0],&h[lane][xyz].fp[0],&scale.fp[0]);
            else blst_fp2_mul(&h[lane][xyz],&h[lane][xyz],&scale);
        }
    }
    for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<group;++c) {
        uint64_t mont[8][6];
        for (unsigned lane=0;lane<8;++lane) memcpy(mont[lane],h[lane][xyz].fp[c].l,sizeof(mont[lane]));
        if (avxpos4_from_mont384(out+(xyz*group+c)*64,mont,radix)) abort();
    }
    p8_representative(out,radix,192*group,salt);
}
static inline int p8_unpack(p8_oracle out[8],const uint64_t *in,unsigned group,unsigned radix)
{
    blst_fp2 h[8][3];memset(h,0,sizeof(h));
    for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<group;++c) {
        uint64_t mont[8][6];
        if (avxpos4_to_mont384(mont,in+(xyz*group+c)*64,radix)) abort();
        for (unsigned lane=0;lane<8;++lane) memcpy(h[lane][xyz].fp[c].l,mont[lane],sizeof(mont[lane]));
    }
    for (unsigned lane=0;lane<8;++lane) {
        if (p8_fp2_zero(&h[lane][2]) && (!p8_fp2_zero(&h[lane][0])||p8_fp2_zero(&h[lane][1]))) return 0;
        if (group==1) {
            blst_fp z2;blst_fp_sqr(&z2,&h[lane][2].fp[0]);
            blst_fp_mul(&out[lane].p1.x,&h[lane][0].fp[0],&h[lane][2].fp[0]);
            blst_fp_mul(&out[lane].p1.y,&h[lane][1].fp[0],&z2);
            out[lane].p1.z=h[lane][2].fp[0];
        } else {
            blst_fp2 z2;blst_fp2_sqr(&z2,&h[lane][2]);
            blst_fp2_mul(&out[lane].p2.x,&h[lane][0],&h[lane][2]);
            blst_fp2_mul(&out[lane].p2.y,&h[lane][1],&z2);
            out[lane].p2.z=h[lane][2];
        }
    }
    return 1;
}
#endif
