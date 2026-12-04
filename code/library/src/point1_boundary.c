#include "avxpos4_point1.h"
#include "avxpos4_point2.h"
#include "avxpos4_point4.h"
#include <string.h>

static int valid(const avxpos4_point1_kernel *k)
{
    return k && k->group>=1 && k->group<=2 &&
           k->layout==AVXPOS4_P1_FUSED && k->words==32*k->group;
}
static void import(uint64_t *out,const uint64_t in[4][6],unsigned g)
{
    if (g==1) avxpos4_fp2lane_from_mont384(out,in);
    else avxpos4_fp4_from_mont384(out,in);
}
static void export(uint64_t out[4][6],const uint64_t *in,unsigned g)
{
    if (g==1) avxpos4_fp2lane_to_mont384(out,in);
    else avxpos4_fp4_to_mont384(out,in);
}
int avxpos4_point1_from_mont384(uint64_t *out,const uint64_t *in,const avxpos4_point1_kernel *k)
{
    if (!out || !in || !valid(k)) return -1;
    uint64_t src[36],tmp[64],f[4][6];unsigned g=k->group;
    memcpy(src,in,3*g*6*sizeof(uint64_t));
    for (unsigned c=0;c<g;++c) {
        memcpy(f[c],src+(g+c)*6,sizeof(f[0]));
        memcpy(f[g+c],src+c*6,sizeof(f[0]));
    }
    import(tmp,(const uint64_t (*)[6])f,g);
    for (unsigned copy=0;copy<2;++copy) for (unsigned c=0;c<g;++c)
        memcpy(f[copy*g+c],src+(2*g+c)*6,sizeof(f[0]));
    import(tmp+16*g,(const uint64_t (*)[6])f,g);
    memcpy(out,tmp,k->words*sizeof(uint64_t));return 0;
}
int avxpos4_point1_to_mont384(uint64_t *out,const uint64_t *in,const avxpos4_point1_kernel *k)
{
    if (!out || !in || !valid(k)) return -1;
    uint64_t dst[36],f[4][6];unsigned g=k->group;
    export(f,in,g);
    for (unsigned c=0;c<g;++c) {
        memcpy(dst+c*6,f[g+c],sizeof(f[0]));
        memcpy(dst+(g+c)*6,f[c],sizeof(f[0]));
    }
    export(f,in+16*g,g);
    for (unsigned c=0;c<g;++c) memcpy(dst+(2*g+c)*6,f[c],sizeof(f[0]));
    memcpy(out,dst,3*g*6*sizeof(uint64_t));return 0;
}
