#ifndef POINT2_ORACLE_H
#define POINT2_ORACLE_H
#include "point8_oracle.h"
#include "avxpos4_point2.h"

/* Independent BLST rescaling and coordinate conversion for tests/benchmarks. */
static inline void p2_raw(uint64_t *out,const p8_oracle in[2],
                          const avxpos4_point2_kernel *k,unsigned salt)
{
    blst_fp2 h[2][3];memset(h,0,sizeof(h));
    int hom=!strcmp(k->coordinates,"homogeneous");
    for (unsigned lane=0;lane<2;++lane) {
        if (p8_inf(in+lane,k->group)) {
            if (hom) p8_small(&h[lane][1].fp[0],1);
            else for (unsigned c=0;c<k->group;++c) {
                p8_small(&h[lane][0].fp[c],salt+lane+17+c);
                p8_small(&h[lane][1].fp[c],salt+lane+23+c);
            }
        } else if (k->group==1) {
            h[lane][0].fp[0]=in[lane].p1.x;
            h[lane][1].fp[0]=in[lane].p1.y;
            h[lane][2].fp[0]=in[lane].p1.z;
            if (hom) {
                blst_fp z2;blst_fp_sqr(&z2,&in[lane].p1.z);
                blst_fp_mul(&h[lane][0].fp[0],&in[lane].p1.x,&in[lane].p1.z);
                blst_fp_mul(&h[lane][2].fp[0],&z2,&in[lane].p1.z);
            }
        } else {
            h[lane][0]=in[lane].p2.x;h[lane][1]=in[lane].p2.y;h[lane][2]=in[lane].p2.z;
            if (hom) {
                blst_fp2 z2;blst_fp2_sqr(&z2,&in[lane].p2.z);
                blst_fp2_mul(&h[lane][0],&in[lane].p2.x,&in[lane].p2.z);
                blst_fp2_mul(&h[lane][2],&z2,&in[lane].p2.z);
            }
        }
        if (k->group==2 && (salt&0x10000) && !p8_inf(in+lane,2)) {
            blst_p2_affine affine;blst_p2_to_affine(&affine,&in[lane].p2);
            h[lane][0]=affine.x;h[lane][1]=affine.y;
            memset(&h[lane][2],0,sizeof(h[lane][2]));p8_small(&h[lane][2].fp[0],1);
        }
        blst_fp2 s,s2,s3;
        p8_small(&s.fp[0],k->group==2&&(salt&0x10000)?0:salt+lane+1);
        p8_small(&s.fp[1],salt+lane+3);
        if (k->group==1) {
            if (hom) s2=s3=s;
            else { blst_fp_sqr(&s2.fp[0],&s.fp[0]);blst_fp_mul(&s3.fp[0],&s2.fp[0],&s.fp[0]); }
            blst_fp_mul(&h[lane][0].fp[0],&h[lane][0].fp[0],&s2.fp[0]);
            blst_fp_mul(&h[lane][1].fp[0],&h[lane][1].fp[0],&s3.fp[0]);
            blst_fp_mul(&h[lane][2].fp[0],&h[lane][2].fp[0],&s.fp[0]);
        } else {
            if (hom) s2=s3=s;
            else { blst_fp2_sqr(&s2,&s);blst_fp2_mul(&s3,&s2,&s); }
            blst_fp2_mul(&h[lane][0],&h[lane][0],&s2);
            blst_fp2_mul(&h[lane][1],&h[lane][1],&s3);
            blst_fp2_mul(&h[lane][2],&h[lane][2],&s);
        }
    }
    for (unsigned lane=0;lane<2;++lane) for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<k->group;++c)
        memcpy(out+((lane*3+xyz)*k->group+c)*6,h[lane][xyz].fp[c].l,6*sizeof(uint64_t));
}

static inline void p2_representative(uint64_t *a,const avxpos4_point2_kernel *k,unsigned salt)
{
    unsigned lanes=k->layout==AVXPOS4_P2_VL?2:k->layout==AVXPOS4_P2_PACKED?4:4*k->group;
    const uint64_t mask=(UINT64_C(1)<<52)-1;
    for (unsigned c=0;c<k->words/(8*lanes);++c) for (unsigned lane=0;lane<lanes;++lane) {
        uint64_t d[8],borrow=0;
        for (unsigned j=0;j<8;++j) {
            uint64_t x=a[c*8*lanes+j*lanes+lane]-p8_pdigit(52,j)-borrow;
            borrow=x>>63;d[j]=x&mask;
        }
        if (!borrow) for (unsigned j=0;j<8;++j) a[c*8*lanes+j*lanes+lane]=d[j];
        /* Exercise congruent but different representatives in duplicated Z. */
        unsigned half=(k->layout==AVXPOS4_P2_FUSED && c==1)?lane/(lanes/2):0;
        if ((lane+c+salt+half)&1) {
            uint64_t carry=0;
            for (unsigned j=0;j<8;++j) {
                uint64_t x=a[c*8*lanes+j*lanes+lane]+p8_pdigit(52,j)+carry;
                a[c*8*lanes+j*lanes+lane]=x&mask;carry=x>>52;
            }
            if (carry) abort();
        }
    }
}

static inline int p2_range(const uint64_t *a,const avxpos4_point2_kernel *k)
{
    unsigned lanes=k->layout==AVXPOS4_P2_VL?2:k->layout==AVXPOS4_P2_PACKED?4:4*k->group;
    uint64_t twice[8],carry=0;
    for (unsigned j=0;j<8;++j) {
        uint64_t v=2*p8_pdigit(52,j)+carry;
        twice[j]=v&((UINT64_C(1)<<52)-1);carry=v>>52;
    }
    for (unsigned c=0;c<k->words/(8*lanes);++c) for (unsigned lane=0;lane<lanes;++lane) {
        int less=0;
        for (int j=7;j>=0;--j) {
            uint64_t v=a[c*8*lanes+(unsigned)j*lanes+lane];
            if (v>>52) return 0;
            if (!less) { if (v>twice[j]) return 0;if (v<twice[j]) less=1; }
        }
        if (!less) return 0;
    }
    if (k->layout==AVXPOS4_P2_FUSED) {
        uint64_t z[2][32];unsigned half=lanes/2;
        for (unsigned side=0;side<2;++side) for (unsigned lane=0;lane<half;++lane) {
            uint64_t d[8],borrow=0;
            for (unsigned j=0;j<8;++j) {
                uint64_t v=a[8*lanes+j*lanes+side*half+lane];
                uint64_t t=v-p8_pdigit(52,j)-borrow;borrow=t>>63;
                d[j]=t&((UINT64_C(1)<<52)-1);z[side][j*half+lane]=v;
            }
            if (!borrow) for (unsigned j=0;j<8;++j) z[side][j*half+lane]=d[j];
        }
        if (memcmp(z[0],z[1],8*half*sizeof(uint64_t))) return 0;
    }
    return 1;
}

static inline void p2_pack(uint64_t *out,const p8_oracle in[2],
                           const avxpos4_point2_kernel *k,unsigned salt)
{
    uint64_t raw[72];p2_raw(raw,in,k,salt);
    if (avxpos4_point2_from_mont384(out,raw,k)) abort();
    p2_representative(out,k,salt);
}

static inline int p2_from_raw(p8_oracle out[2],const uint64_t *raw,
                              const avxpos4_point2_kernel *k)
{
    blst_fp2 h[2][3];memset(h,0,sizeof(h));
    for (unsigned lane=0;lane<2;++lane) for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<k->group;++c)
        memcpy(h[lane][xyz].fp[c].l,raw+((lane*3+xyz)*k->group+c)*6,6*sizeof(uint64_t));
    for (unsigned lane=0;lane<2;++lane) {
        if (!strcmp(k->coordinates,"homogeneous")) {
            if (p8_fp2_zero(&h[lane][2])&&(!p8_fp2_zero(&h[lane][0])||p8_fp2_zero(&h[lane][1]))) return 0;
            if (k->group==1) {
                blst_fp z2;blst_fp_sqr(&z2,&h[lane][2].fp[0]);
                blst_fp_mul(&h[lane][0].fp[0],&h[lane][0].fp[0],&h[lane][2].fp[0]);
                blst_fp_mul(&h[lane][1].fp[0],&h[lane][1].fp[0],&z2);
            } else {
                blst_fp2 z2;blst_fp2_sqr(&z2,&h[lane][2]);
                blst_fp2_mul(&h[lane][0],&h[lane][0],&h[lane][2]);
                blst_fp2_mul(&h[lane][1],&h[lane][1],&z2);
            }
        }
        if (k->group==1) { out[lane].p1.x=h[lane][0].fp[0];out[lane].p1.y=h[lane][1].fp[0];out[lane].p1.z=h[lane][2].fp[0]; }
        else { out[lane].p2.x=h[lane][0];out[lane].p2.y=h[lane][1];out[lane].p2.z=h[lane][2]; }
    }
    return 1;
}

static inline int p2_unpack(p8_oracle out[2],const uint64_t *in,const avxpos4_point2_kernel *k)
{
    uint64_t raw[72];
    if (avxpos4_point2_to_mont384(raw,in,k)) abort();
    return p2_from_raw(out,raw,k);
}
#endif
