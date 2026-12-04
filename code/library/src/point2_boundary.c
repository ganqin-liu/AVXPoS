#include "avxpos4_point2.h"
#include "avxpos4_point4.h"
#include <string.h>

static int valid(const avxpos4_point2_kernel *k)
{
    if (!k || k->group<1 || k->group>2) return 0;
    switch (k->layout) {
    case AVXPOS4_P2_VL:return k->group==1 && k->words==48;
    case AVXPOS4_P2_PACKED:return k->group==2 && k->words==96;
    case AVXPOS4_P2_FUSED:return k->words==64*k->group;
    default:return 0;
    }
}
static void import(uint64_t *out,const uint64_t in[8][6],unsigned fields)
{
    if (fields==2) avxpos4_fp2lane_from_mont384(out,in);
    else if (fields==4) avxpos4_fp4_from_mont384(out,in);
    else (void)avxpos4_from_mont384(out,in,52);
}
static void export(uint64_t out[8][6],const uint64_t *in,unsigned fields)
{
    if (fields==2) avxpos4_fp2lane_to_mont384(out,in);
    else if (fields==4) avxpos4_fp4_to_mont384(out,in);
    else (void)avxpos4_to_mont384(out,in,52);
}
int avxpos4_point2_from_mont384(uint64_t *out,const uint64_t *in,const avxpos4_point2_kernel *k)
{
    if (!out || !in || !valid(k)) return -1;
    uint64_t src[72],tmp[128],f[8][6];unsigned g=k->group;
    memcpy(src,in,2*3*g*6*sizeof(uint64_t));
    if (k->layout!=AVXPOS4_P2_FUSED) {
        for (unsigned xyz=0;xyz<3;++xyz) {
            for (unsigned lane=0;lane<2;++lane) for (unsigned c=0;c<g;++c)
                memcpy(f[lane*g+c],src+((lane*3+xyz)*g+c)*6,sizeof(f[0]));
            import(tmp+xyz*16*g,(const uint64_t (*)[6])f,2*g);
        }
    } else {
        for (unsigned lane=0;lane<2;++lane) for (unsigned c=0;c<g;++c) {
            memcpy(f[lane*g+c],src+((lane*3+1)*g+c)*6,sizeof(f[0]));
            memcpy(f[(lane+2)*g+c],src+(lane*3*g+c)*6,sizeof(f[0]));
        }
        import(tmp,(const uint64_t (*)[6])f,4*g);
        for (unsigned copy=0;copy<2;++copy) for (unsigned lane=0;lane<2;++lane) for (unsigned c=0;c<g;++c)
            memcpy(f[(copy*2+lane)*g+c],src+((lane*3+2)*g+c)*6,sizeof(f[0]));
        import(tmp+32*g,(const uint64_t (*)[6])f,4*g);
    }
    memcpy(out,tmp,k->words*sizeof(uint64_t));return 0;
}
int avxpos4_point2_to_mont384(uint64_t *out,const uint64_t *in,const avxpos4_point2_kernel *k)
{
    if (!out || !in || !valid(k)) return -1;
    uint64_t dst[72],f[8][6];unsigned g=k->group;
    if (k->layout!=AVXPOS4_P2_FUSED) {
        for (unsigned xyz=0;xyz<3;++xyz) {
            export(f,in+xyz*16*g,2*g);
            for (unsigned lane=0;lane<2;++lane) for (unsigned c=0;c<g;++c)
                memcpy(dst+((lane*3+xyz)*g+c)*6,f[lane*g+c],sizeof(f[0]));
        }
    } else {
        export(f,in,4*g);
        for (unsigned lane=0;lane<2;++lane) for (unsigned c=0;c<g;++c) {
            memcpy(dst+(lane*3*g+c)*6,f[(lane+2)*g+c],sizeof(f[0]));
            memcpy(dst+((lane*3+1)*g+c)*6,f[lane*g+c],sizeof(f[0]));
        }
        export(f,in+32*g,4*g);
        for (unsigned lane=0;lane<2;++lane) for (unsigned c=0;c<g;++c)
            memcpy(dst+((lane*3+2)*g+c)*6,f[lane*g+c],sizeof(f[0]));
    }
    memcpy(out,dst,2*3*g*6*sizeof(uint64_t));return 0;
}
