#include "hash1_internal.h"
#include "eprime_internal.h"
#include "hash2_internal.h"
#include "avxpos4_point4.h"
#include "native_transport.h"
#include "optimization_config.h"
#include <string.h>
void avxpos4_g2_hash_to_eprime1(blst_p2 *out,const unsigned char *msg,size_t msg_len,
    const unsigned char *dst,size_t dst_len,const unsigned char *aug,size_t aug_len)
{
    static const unsigned char empty[1]={0};
    if (!msg) { msg=empty;msg_len=0; }
    if (!dst) { dst=empty;dst_len=0; }
    if (!aug) { aug=empty;aug_len=0; }
    vec384x u[2];blst_p2 a,b;
    hash_to_field(u[0],4,aug,aug_len,msg,msg_len,dst,dst_len);
    map_to_isogenous_E2((POINTonE23 *)(void *)&a,u[0]);
    map_to_isogenous_E2((POINTonE23 *)(void *)&b,u[1]);
    avxpos4_eprime_add_mont384((uint64_t *)out,(const uint64_t *)&a,(const uint64_t *)&b);
}
void avxpos4_g2_hash_backend1(blst_p2 *out,const blst_p2 *in)
{
    avxpos4_g2_jac1 native;const avxpos4_point1_kernel *k=avxpos4_point1_select(2,"jacobian","add");
    avxpos4_point1_from_mont384((uint64_t *)&native,(const uint64_t *)in,k);
    avxpos4_r52_g2_isogeny1(&native,&native,1);
    avxpos4_r52_g2_clear_cofactor1(&native,&native);
    avxpos4_point1_to_mont384((uint64_t *)out,(const uint64_t *)&native,k);
}
/* Exactly two useful SWU inputs belonging to ONE message. XMD and reduction
 * have the same NULL/length convention as the scalar frontend above. */
static void hash_swu2(avxpos4_g2_jac2 *out,const unsigned char *msg,size_t msg_len,
    const unsigned char *dst,size_t dst_len,const unsigned char *aug,size_t aug_len)
{
    static const unsigned char empty[1]={0};
    if (!msg) { msg=empty;msg_len=0; }
    if (!dst) { dst=empty;dst_len=0; }
    if (!aug) { aug=empty;aug_len=0; }
    vec384x u[2];uint64_t words[4][6],native[32];
    hash_to_field(u[0],4,aug,aug_len,msg,msg_len,dst,dst_len);
    memcpy(words,u,sizeof(words));
    avxpos4_fp4_from_mont384(native,(const uint64_t (*)[6])words);
    avxpos4_r52_g2_swu2(out,native,1);
}
void avxpos4_hash_to_g2_1x_mode(blst_p2 *out,const unsigned char *msg,size_t msg_len,
    const unsigned char *dst,size_t dst_len,const unsigned char *aug,size_t aug_len,unsigned mode)
{
    blst_p2 point;
    if (!mode) {
        avxpos4_g2_hash_to_eprime1(&point,msg,msg_len,dst,dst_len,aug,aug_len);
    } else {
        avxpos4_g2_jac2 images;
        hash_swu2(&images,msg,msg_len,dst,dst_len,aug,aug_len);
        if (mode==1) {
            blst_p2 p[2];
            avxpos4_point2_to_mont384((uint64_t *)p,(const uint64_t *)&images,
                avxpos4_point2_select(2,"jacobian","add"));
            avxpos4_eprime_add_mont384((uint64_t *)&point,(const uint64_t *)&p[0],(const uint64_t *)&p[1]);
        } else {
            avxpos4_g2_jac2 swapped;avxpos4_g2_jac1 native;
            /* Pair image 0 with 1 in each lane. This E-prime ADD includes
             * A'=240i; target-curve a=0 point ADD is not interchangeable. */
            for (unsigned j=0;j<8;++j) for (unsigned k=0;k<8;++k) {
                swapped.xy[8*j+k]=images.xy[8*j+(k^2)];
                swapped.zz[8*j+k]=images.zz[8*j+(k^2)];
            }
            avxpos4_r52_g2_isogenous_add2(&images,&images,&swapped);
            avxpos4_g2_2_to_1(&native,&images,0);
            avxpos4_r52_g2_isogeny1(&native,&native,1);
            avxpos4_r52_g2_clear_cofactor1(&native,&native);
            avxpos4_point1_to_mont384((uint64_t *)out,(const uint64_t *)&native,
                avxpos4_point1_select(2,"jacobian","add"));
            return;
        }
    }
    avxpos4_g2_hash_backend1(out,&point);
}
void avxpos4_hash_to_g2_1x(blst_p2 *out,const unsigned char *msg,size_t msg_len,
    const unsigned char *dst,size_t dst_len,const unsigned char *aug,size_t aug_len)
{
    avxpos4_hash_to_g2_1x_mode(out,msg,msg_len,dst,dst_len,aug,aug_len,AVXPOS4_OPT_HASH1_SWU2);
}
