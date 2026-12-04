#include "avxpos4_point4.h"
#include <string.h>

static int valid(const avxpos4_point4_kernel *k)
{
    if (!k || k->group<1 || k->group>2) return 0;
    switch (k->layout) {
    case AVXPOS4_P4_VL: return k->words==96*k->group;
    case AVXPOS4_P4_PACKED: return k->group==2 && k->words==192;
    case AVXPOS4_P4_FUSED: return k->group==1 && k->words==128;
    default: return 0;
    }
}

int avxpos4_point4_from_mont384(uint64_t *out,const uint64_t *in,
                             const avxpos4_point4_kernel *k)
{
    if (!out || !in || !valid(k)) return -1;
    uint64_t src[144],tmp[192],f[8][6];
    memcpy(src,in,4*3*k->group*6*sizeof(uint64_t));
    if (k->layout==AVXPOS4_P4_VL) {
        for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<k->group;++c) {
            for (unsigned lane=0;lane<4;++lane)
                memcpy(f[lane],src+((lane*3+xyz)*k->group+c)*6,sizeof(f[lane]));
            avxpos4_fp4_from_mont384(tmp+(xyz*k->group+c)*32,(const uint64_t (*)[6])f);
        }
    } else if (k->layout==AVXPOS4_P4_PACKED) {
        for (unsigned xyz=0;xyz<3;++xyz) {
            for (unsigned lane=0;lane<4;++lane) for (unsigned c=0;c<2;++c)
                memcpy(f[2*lane+c],src+((lane*3+xyz)*2+c)*6,sizeof(f[0]));
            avxpos4_from_mont384(tmp+xyz*64,(const uint64_t (*)[6])f,52);
        }
    } else {
        for (unsigned lane=0;lane<4;++lane) {
            memcpy(f[lane],src+(lane*3+1)*6,sizeof(f[0]));
            memcpy(f[lane+4],src+(lane*3)*6,sizeof(f[0]));
        }
        avxpos4_from_mont384(tmp,(const uint64_t (*)[6])f,52);
        for (unsigned lane=0;lane<8;++lane)
            memcpy(f[lane],src+((lane%4)*3+2)*6,sizeof(f[0]));
        avxpos4_from_mont384(tmp+64,(const uint64_t (*)[6])f,52);
    }
    memcpy(out,tmp,k->words*sizeof(uint64_t));
    return 0;
}

int avxpos4_point4_to_mont384(uint64_t *out,const uint64_t *in,
                           const avxpos4_point4_kernel *k)
{
    if (!out || !in || !valid(k)) return -1;
    uint64_t dst[144],f[8][6];
    if (k->layout==AVXPOS4_P4_VL) {
        for (unsigned xyz=0;xyz<3;++xyz) for (unsigned c=0;c<k->group;++c) {
            avxpos4_fp4_to_mont384((uint64_t (*)[6])f,in+(xyz*k->group+c)*32);
            for (unsigned lane=0;lane<4;++lane)
                memcpy(dst+((lane*3+xyz)*k->group+c)*6,f[lane],sizeof(f[0]));
        }
    } else if (k->layout==AVXPOS4_P4_PACKED) {
        for (unsigned xyz=0;xyz<3;++xyz) {
            avxpos4_to_mont384(f,in+xyz*64,52);
            for (unsigned lane=0;lane<4;++lane) for (unsigned c=0;c<2;++c)
                memcpy(dst+((lane*3+xyz)*2+c)*6,f[2*lane+c],sizeof(f[0]));
        }
    } else {
        avxpos4_to_mont384(f,in,52);
        for (unsigned lane=0;lane<4;++lane) {
            memcpy(dst+(lane*3)*6,f[lane+4],sizeof(f[0]));
            memcpy(dst+(lane*3+1)*6,f[lane],sizeof(f[0]));
        }
        avxpos4_to_mont384(f,in+64,52);
        for (unsigned lane=0;lane<4;++lane)
            memcpy(dst+(lane*3+2)*6,f[lane],sizeof(f[0]));
    }
    memcpy(out,dst,4*3*k->group*6*sizeof(uint64_t));
    return 0;
}
