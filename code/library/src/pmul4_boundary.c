#include "pmul4_internal.h"
#include "field4_internal.h"
#include "host_profile.h"
#include "avxpos4_point4.h"
#include <stdatomic.h>

int avxpos4_r52_g1_pmul4_fused_mode(uint64_t out[128],const uint64_t in[128],const uint8_t *const scalars[4],size_t nbits,unsigned width,unsigned scan);
int avxpos4_r52_g1_pmul4_fused(uint64_t out[128],const uint64_t in[128],const uint8_t *const scalars[4],size_t nbits);
/* Zen 5 (src/host_profile.h): four-point G1 scalar multiplication in the fused layout, whose paired products fill
 * all eight lanes (measured faster there); the VL layout is used on every other host. */
static const avxpos4_point4_kernel *fused_descriptor(void)
{
    static _Atomic(const avxpos4_point4_kernel *) cached;
    const avxpos4_point4_kernel *k=atomic_load_explicit(&cached,memory_order_relaxed);
    if (!k) {
        for (size_t i=0;i<avxpos4_point4_kernel_count;++i)
            if (!strcmp(avxpos4_point4_kernels[i].name,"r52_g1_4_fused_comba_fused_unified")) k=&avxpos4_point4_kernels[i];
        atomic_store_explicit(&cached,k,memory_order_relaxed);
    }
    return k;
}
/* mode=0: default window and scan for nbits (as in the VL path); mode=1: the given width and scan. */
static int p1_affine_pmul4_fused(blst_p1 out[4],const blst_p1_affine in[4],const uint8_t *const scalars[4],size_t nbits,int mode,unsigned width,unsigned scan)
{
    const avxpos4_point4_kernel *k=fused_descriptor();
    if (!k) return -1;
    static const uint64_t one_words[6]={1,0,0,0,0,0};
    blst_fp one;blst_fp_from_uint64(&one,one_words);
    uint64_t src[4*3*6],native[128];
    for (unsigned lane=0;lane<4;++lane) {
        uint64_t nonzero=0;
        for (unsigned j=0;j<6;++j) nonzero|=in[lane].x.l[j]|in[lane].y.l[j];
        uint64_t keep=0-(uint64_t)((nonzero|(0-nonzero))>>63);
        memcpy(src+(lane*3)*6,in[lane].x.l,48);memcpy(src+(lane*3+1)*6,in[lane].y.l,48);
        for (unsigned j=0;j<6;++j) src[(lane*3+2)*6+j]=one.l[j]&keep;
    }
    if (avxpos4_point4_from_mont384(native,src,k)) return -1;
    if (nbits && (mode?avxpos4_r52_g1_pmul4_fused_mode(native,native,scalars,nbits,width,scan)
                     :avxpos4_r52_g1_pmul4_fused(native,native,scalars,nbits))) return -1;
    if (avxpos4_point4_to_mont384(src,native,k)) return -1;
    for (unsigned lane=0;lane<4;++lane) {
        memcpy(out[lane].x.l,src+(lane*3)*6,48);memcpy(out[lane].y.l,src+(lane*3+1)*6,48);memcpy(out[lane].z.l,src+(lane*3+2)*6,48);
    }
    return 0;
}

void avxpos4_pmul4_pack(uint64_t *out,const void *in,unsigned group)
{
    uint64_t x[8][6],y[8][6];uint8_t finite=0;
    const blst_p1_affine *p1=in;const blst_p2_affine *p2=in;
    for (unsigned lane=0;lane<4;++lane) {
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
        avxpos4_fp4_from_mont384(out,(const uint64_t (*)[6])x);avxpos4_fp4_from_mont384(out+32,(const uint64_t (*)[6])y);
        f4_keep(out+64,f4_one,finite);
    } else {
        (void)avxpos4_from_mont384(out,(const uint64_t (*)[6])x,52);(void)avxpos4_from_mont384(out+64,(const uint64_t (*)[6])y,52);
        f2_keep(out+128,f2_one,finite);
    }
}
static void unpack(void *out,const uint64_t *in,unsigned group)
{
    uint64_t mont[8][6];blst_p1 *p1=out;blst_p2 *p2=out;
    for (unsigned xyz=0;xyz<3;++xyz) {
        if (group==1) avxpos4_fp4_to_mont384(mont,in+32*xyz);
        else (void)avxpos4_to_mont384(mont,in+64*xyz,52);
        for (unsigned lane=0;lane<4;++lane) {
            void *target=group==1?(void *)(xyz==0?&p1[lane].x:xyz==1?&p1[lane].y:&p1[lane].z):
                (void *)(xyz==0?&p2[lane].x:xyz==1?&p2[lane].y:&p2[lane].z);
            memcpy(target,mont+group*lane,group*sizeof(mont[0]));
        }
    }
}
int avxpos4_p1_affine_pmul4_mode(blst_p1 out[4],const blst_p1_affine in[4],const uint8_t *const scalars[4],size_t nbits,unsigned width,unsigned scan)
{
    if (!out || !in || nbits>512 || width<3 || width>6 || scan>1) return -1;
    if (avxpos4_host_profile()==AVXPOS4_HOST_ZEN5) return p1_affine_pmul4_fused(out,in,scalars,nbits,1,width,scan);
    avxpos4_g1_jac4 point;avxpos4_pmul4_pack((uint64_t *)&point,in,1);
    if (nbits) (void)avxpos4_r52_g1_pmul4_mode(&point,&point,scalars,nbits,width,scan);
    unpack(out,(const uint64_t *)&point,1);return 0;
}
int avxpos4_p2_affine_pmul4_mode(blst_p2 out[4],const blst_p2_affine in[4],const uint8_t *const scalars[4],size_t nbits,unsigned width,unsigned scan)
{
    if (!out || !in || nbits>512 || width<3 || width>6 || scan>1) return -1;
    avxpos4_g2_jac4 point;avxpos4_pmul4_pack((uint64_t *)&point,in,2);
    if (nbits) (void)avxpos4_r52_g2_pmul4_mode(&point,&point,scalars,nbits,width,scan);
    unpack(out,(const uint64_t *)&point,2);return 0;
}
int avxpos4_p1_affine_pmul4(blst_p1 out[4],const blst_p1_affine in[4],const uint8_t *const scalars[4],size_t nbits)
{
    if (!out || !in || nbits>512) return -1;
    if (avxpos4_host_profile()==AVXPOS4_HOST_ZEN5) return p1_affine_pmul4_fused(out,in,scalars,nbits,0,0,0);
    avxpos4_g1_jac4 point;avxpos4_pmul4_pack((uint64_t *)&point,in,1);
    if (nbits) (void)avxpos4_r52_g1_pmul4(&point,&point,scalars,nbits);
    unpack(out,(const uint64_t *)&point,1);return 0;
}
int avxpos4_p2_affine_pmul4(blst_p2 out[4],const blst_p2_affine in[4],const uint8_t *const scalars[4],size_t nbits)
{
    if (!out || !in || nbits>512) return -1;
    avxpos4_g2_jac4 point;avxpos4_pmul4_pack((uint64_t *)&point,in,2);
    if (nbits) (void)avxpos4_r52_g2_pmul4(&point,&point,scalars,nbits);
    unpack(out,(const uint64_t *)&point,2);return 0;
}
