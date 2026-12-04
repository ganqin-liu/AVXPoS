#ifndef ARTIFACT_POINT8_ORACLE_H
#define ARTIFACT_POINT8_ORACLE_H
#include "jacobian8_oracle.h"
#include "../bench/artifact_point8.h"
#define A48_FP(point,group,xyz,c) ((group)==1 ? \
    ((xyz)==0?&(point)->p1.x:(xyz)==1?&(point)->p1.y:&(point)->p1.z) : \
    ((xyz)==0?&(point)->p2.x.fp[c]:(xyz)==1?&(point)->p2.y.fp[c]:&(point)->p2.z.fp[c]))

static inline void a48_pack(uint64_t *out,const p8_oracle p[8],unsigned group)
{
    for (unsigned lane=0;lane<8;++lane) for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<group;++c) {
        const uint64_t *a=A48_FP(&p[lane],group,xyz,c)->l;
        for (unsigned j=0;j<8;++j) {
            unsigned word=j*48/64,shift=j*48%64;
            uint64_t v=a[word]>>shift;
            if (shift&&word+1<6) v|=a[word+1]<<(64-shift);
            out[(xyz*group+c)*64+j*8+lane]=v&UINT64_C(0xffffffffffff);
        }
    }
}
static inline void a48_unpack(p8_oracle p[8],const uint64_t *in,unsigned group)
{
    static const uint64_t modulus[6]={UINT64_C(0xb9feffffffffaaab),UINT64_C(0x1eabfffeb153ffff),
        UINT64_C(0x6730d2a0f6b0f624),UINT64_C(0x64774b84f38512bf),
        UINT64_C(0x4b1ba7b6434bacd7),UINT64_C(0x1a0111ea397fe69a)};
    memset(p,0,8*sizeof(*p));
    for (unsigned lane=0;lane<8;++lane) for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<group;++c) {
        uint64_t *a=A48_FP(&p[lane],group,xyz,c)->l;
        for (unsigned j=0;j<8;++j) {
            uint64_t v=in[(xyz*group+c)*64+j*8+lane];
            if (v>>48) abort();
            unsigned word=j*48/64,shift=j*48%64;
            a[word]|=v<<shift;
            if (shift&&word+1<6) a[word+1]|=v>>(64-shift);
        }
        for (;;) {
            uint64_t t[6],borrow=0;
            for (unsigned j=0;j<6;++j) {
                __uint128_t sub=(__uint128_t)modulus[j]+borrow;
                t[j]=a[j]-(uint64_t)sub;borrow=((__uint128_t)a[j]<sub);
            }
            if (borrow) break;
            memcpy(a,t,sizeof(t));
        }
    }
}
#undef A48_FP
#endif
